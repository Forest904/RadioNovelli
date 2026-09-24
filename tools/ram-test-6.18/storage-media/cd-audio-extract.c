/* Extract a short CD-DA clip as a standard little-endian PCM WAV in RAM. */
#include <fcntl.h>
#include <linux/cdrom.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>

static int msf_lba(const struct cdrom_msf0 *m)
{
    return ((int)m->minute * 60 + m->second) * 75 + m->frame - 150;
}

static void put_le16(unsigned char *p, uint16_t value)
{
    p[0] = (unsigned char)value;
    p[1] = (unsigned char)(value >> 8);
}

static void put_le32(unsigned char *p, uint32_t value)
{
    p[0] = (unsigned char)value;
    p[1] = (unsigned char)(value >> 8);
    p[2] = (unsigned char)(value >> 16);
    p[3] = (unsigned char)(value >> 24);
}

static int write_all(int fd, const void *buffer, size_t length)
{
    const unsigned char *p = buffer;
    while (length) {
        ssize_t written = write(fd, p, length);
        if (written <= 0) {
            perror("write");
            return -1;
        }
        p += written;
        length -= (size_t)written;
    }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc != 5) {
        fprintf(stderr, "usage: %s /dev/sr0 TRACK 1..5 /tmp/clip.wav\n", argv[0]);
        return 2;
    }
    const char *device = argv[1];
    int track = atoi(argv[2]);
    int seconds = atoi(argv[3]);
    const char *output = argv[4];
    if (track < 1 || seconds < 1 || seconds > 5 || strncmp(output, "/tmp/", 5)) {
        fprintf(stderr, "track must be positive, duration 1..5 s, output under /tmp\n");
        return 2;
    }

    int cd = -1, out = -1, rc = 1;
    cd = open(device, O_RDONLY | O_NONBLOCK);
    if (cd < 0) { perror(device); goto done; }
    struct cdrom_tochdr hdr;
    if (ioctl(cd, CDROMREADTOCHDR, &hdr)) { perror("CDROMREADTOCHDR"); goto done; }
    if (track < hdr.cdth_trk0 || track > hdr.cdth_trk1) {
        fprintf(stderr, "track %d outside %u..%u\n", track, hdr.cdth_trk0, hdr.cdth_trk1);
        goto done;
    }
    struct cdrom_tocentry cur = {
        .cdte_track = (uint8_t)track, .cdte_format = CDROM_MSF
    };
    struct cdrom_tocentry next = {
        .cdte_track = track == hdr.cdth_trk1 ? CDROM_LEADOUT : (uint8_t)(track + 1),
        .cdte_format = CDROM_MSF
    };
    if (ioctl(cd, CDROMREADTOCENTRY, &cur) || ioctl(cd, CDROMREADTOCENTRY, &next)) {
        perror("CDROMREADTOCENTRY"); goto done;
    }
    if (cur.cdte_ctrl & CDROM_DATA_TRACK) {
        fprintf(stderr, "track %d is data\n", track); goto done;
    }
    int sector = msf_lba(&cur.cdte_addr.msf);
    int end = msf_lba(&next.cdte_addr.msf);
    if (sector + seconds * 75 < end) end = sector + seconds * 75;
    uint32_t data_bytes = (uint32_t)(end - sector) * CD_FRAMESIZE_RAW;

    out = open(output, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (out < 0) { perror(output); goto done; }
    unsigned char wav[44] = {0};
    memcpy(wav, "RIFF", 4); put_le32(wav + 4, 36 + data_bytes);
    memcpy(wav + 8, "WAVEfmt ", 8); put_le32(wav + 16, 16);
    put_le16(wav + 20, 1); put_le16(wav + 22, 2);
    put_le32(wav + 24, 44100); put_le32(wav + 28, 44100 * 4);
    put_le16(wav + 32, 4); put_le16(wav + 34, 16);
    memcpy(wav + 36, "data", 4); put_le32(wav + 40, data_bytes);
    if (write_all(out, wav, sizeof(wav))) goto done;

    unsigned char data[CD_FRAMESIZE_RAW * 16];
    uint64_t samples = 0, nonzero = 0, absolute_sum = 0;
    unsigned int peak = 0;
    while (sector < end) {
        int frames = end - sector > 16 ? 16 : end - sector;
        struct cdrom_read_audio read = {
            .addr_format = CDROM_LBA, .nframes = frames, .buf = data
        };
        read.addr.lba = sector;
        if (ioctl(cd, CDROMREADAUDIO, &read)) { perror("CDROMREADAUDIO"); goto done; }
        size_t length = (size_t)frames * CD_FRAMESIZE_RAW;
        /* CD-DA is already signed S16_LE.  Preserve the bytes exactly. */
        for (size_t i = 0; i < length; i += 2) {
            int16_t sample = (int16_t)((uint16_t)data[i] |
                ((uint16_t)data[i + 1] << 8));
            unsigned int magnitude = sample < 0 ? (unsigned int)(-(int32_t)sample) :
                (unsigned int)sample;
            samples++;
            nonzero += sample != 0;
            absolute_sum += magnitude;
            if (magnitude > peak) peak = magnitude;
        }
        if (write_all(out, data, length)) goto done;
        sector += frames;
    }
    if (close(out)) { out = -1; perror("close output"); goto done; }
    out = -1;
    printf("CDDA_EXTRACT track=%d seconds=%d bytes=%u samples=%llu nonzero=%llu "
           "peak=%u mean_abs=%llu format=WAV_S16_LE source_endian=little\n",
           track, seconds, data_bytes + 44,
           (unsigned long long)samples, (unsigned long long)nonzero, peak,
           (unsigned long long)(samples ? absolute_sum / samples : 0));
    rc = nonzero ? 0 : 3;
done:
    if (out >= 0) close(out);
    if (cd >= 0) close(cd);
    if (rc) unlink(output);
    return rc;
}
