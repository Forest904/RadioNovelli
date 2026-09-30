/* Read CD-DA sectors and write them directly to the validated TinyALSA PCM. */
#include <tinyalsa/asoundlib.h>
#include <fcntl.h>
#include <linux/cdrom.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

static int msf_lba(const struct cdrom_msf0 *m)
{
    return ((int)m->minute * 60 + m->second) * 75 + m->frame - 150;
}

int main(int argc, char **argv)
{
    const char *device = argc > 1 ? argv[1] : "/dev/sr0";
    int track = argc > 2 ? atoi(argv[2]) : 1;
    int seconds = argc > 3 ? atoi(argv[3]) : 20;
    int attenuation_shift = argc > 4 ? atoi(argv[4]) : 0;
    if (track < 1 || seconds < 1 || seconds > 180 ||
        attenuation_shift < 0 || attenuation_shift > 4) {
        fprintf(stderr, "usage: %s [/dev/sr0] [track] [1..180 seconds] "
                "[attenuation shift 0..4]\n", argv[0]);
        return 2;
    }
    int cd = open(device, O_RDONLY | O_NONBLOCK);
    if (cd < 0) { perror(device); return 1; }
    struct cdrom_tochdr hdr;
    if (ioctl(cd, CDROMREADTOCHDR, &hdr)) { perror("CDROMREADTOCHDR"); return 1; }
    if (track < hdr.cdth_trk0 || track > hdr.cdth_trk1) {
        fprintf(stderr, "track %d outside %u..%u\n", track, hdr.cdth_trk0, hdr.cdth_trk1);
        return 1;
    }
    struct cdrom_tocentry cur = {.cdte_track = (uint8_t)track, .cdte_format = CDROM_MSF};
    struct cdrom_tocentry next = {
        .cdte_track = track == hdr.cdth_trk1 ? CDROM_LEADOUT : (uint8_t)(track + 1),
        .cdte_format = CDROM_MSF
    };
    if (ioctl(cd, CDROMREADTOCENTRY, &cur) || ioctl(cd, CDROMREADTOCENTRY, &next)) {
        perror("CDROMREADTOCENTRY"); return 1;
    }
    if (cur.cdte_ctrl & CDROM_DATA_TRACK) {
        fprintf(stderr, "track %d is data\n", track); return 1;
    }
    int sector = msf_lba(&cur.cdte_addr.msf);
    int end = msf_lba(&next.cdte_addr.msf);
    if (end - sector < seconds * 75) {
        fprintf(stderr, "track too short for %d seconds\n", seconds);
        close(cd);
        return 1;
    }
    if (sector + seconds * 75 < end) end = sector + seconds * 75;
    if (argc == 6 && !strcmp(argv[5], "check")) {
        printf("CDDA_TOC_PASS track=%d seconds=%d sectors=%d\n",
               track, seconds, end - sector);
        close(cd);
        return 0;
    }

    /* Prime one sector before opening/timing PCM.  A stopped optical drive can
     * need several seconds to spin up; that latency is media access, not an
     * ALSA underrun and must not invalidate the real-time transfer check.
     */
    unsigned char data[CD_FRAMESIZE_RAW];
    struct cdrom_read_audio first = {
        .addr_format = CDROM_LBA, .nframes = 1, .buf = data
    };
    first.addr.lba = sector;
    if (ioctl(cd, CDROMREADAUDIO, &first)) {
        perror("CDROMREADAUDIO prime");
        close(cd);
        return 1;
    }

    struct pcm_config cfg = {
        .channels = 2, .rate = 44100, .period_size = 588, .period_count = 4,
        .format = PCM_FORMAT_S16_LE, .start_threshold = 588,
        .stop_threshold = 2352, .silence_threshold = 0
    };
    struct pcm *pcm = pcm_open(0, 0, PCM_OUT, &cfg);
    if (!pcm || !pcm_is_ready(pcm)) {
        fprintf(stderr, "PCM open failed: %s\n", pcm ? pcm_get_error(pcm) : "allocation");
        if (pcm) pcm_close(pcm);
        return 1;
    }
    struct timespec begin, finish;
    clock_gettime(CLOCK_MONOTONIC, &begin);
    int sectors = 0;
    while (sector < end) {
        if (sectors) {
            struct cdrom_read_audio read = {
                .addr_format = CDROM_LBA, .nframes = 1, .buf = data
            };
            read.addr.lba = sector;
            if (ioctl(cd, CDROMREADAUDIO, &read)) {
                perror("CDROMREADAUDIO"); return 1;
            }
        }
        /* READ CD returns the native CD-DA byte stream.  CD-DA samples and
         * S16_LE are both least-significant byte first; swapping here was the
         * ram11k defect that turned music into full-level static.  Apply only
         * the optional signed attenuation used by the guarded speaker test.
         */
        if (attenuation_shift) {
            for (size_t i = 0; i < sizeof(data); i += 2) {
                int16_t sample = (int16_t)((uint16_t)data[i] |
                    ((uint16_t)data[i + 1] << 8));
                sample = (int16_t)(sample >> attenuation_shift);
                data[i] = (unsigned char)((uint16_t)sample & 0xff);
                data[i + 1] = (unsigned char)((uint16_t)sample >> 8);
            }
        }
        int written = pcm_writei(pcm, data, 588);
        if (written != 588) {
            fprintf(stderr, "PCM write returned %d: %s\n", written, pcm_get_error(pcm));
            return 1;
        }
        sector++;
        sectors++;
    }
    clock_gettime(CLOCK_MONOTONIC, &finish);
    double elapsed = finish.tv_sec - begin.tv_sec +
        (finish.tv_nsec - begin.tv_nsec) / 1000000000.0;
    printf("CDDA_PCM track=%d sectors=%d seconds=%d elapsed=%.3f "
           "format=S16_LE source_endian=little attenuation_shift=%d\n",
           track, sectors, seconds, elapsed, attenuation_shift);
    pcm_close(pcm);
    close(cd);
    return elapsed > seconds - 1 && elapsed < seconds + 3 ? 0 : 3;
}
