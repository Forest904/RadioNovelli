/* Translate the geometry binding of the existing v1 FM/DAB cache in the rescue.
 * Preserve all station records and timestamps. The original p10 image is the
 * rollback for this translation. */
#include <fcntl.h>
#include <openssl/sha.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

enum { HEADER = 192, ENTRY = 196, ID_AT = 96, HASH_AT = 160, MAX_RECORDS = 411 };

static const char old_identity[] =
    "150100384753443452137d1358903400|0d52e73e-cf1f-43d0-a574-ae29aab6fb90|"
    "radio4g-u28a-v2-2gib|3272704|4194304|7475200|7405568";
static const char new_identity[] =
    "150100384753443452137d1358903400|0d52e73e-cf1f-43d0-a574-ae29aab6fb90|"
    "radio4g-u28a-v3-2p5gib|3272704|5242880|8523776|6356992";

static uint32_t le32(const unsigned char *data)
{
    return (uint32_t)data[0] | (uint32_t)data[1] << 8 |
           (uint32_t)data[2] << 16 | (uint32_t)data[3] << 24;
}

static int read_cache(const char *path, unsigned char *data, size_t *length)
{
    int fd = open(path, O_RDONLY | O_NONBLOCK | O_NOFOLLOW | O_CLOEXEC);
    if (fd < 0)
        return 0;
    struct stat info;
    if (fstat(fd, &info) || !S_ISREG(info.st_mode) || info.st_uid != geteuid() ||
        (info.st_mode & 077) || info.st_size < HEADER || info.st_size > HEADER + MAX_RECORDS * ENTRY) {
        close(fd);
        return 0;
    }
    FILE *stream = fdopen(fd, "rb");
    if (!stream) {
        close(fd);
        return 0;
    }
    *length = (size_t)info.st_size;
    int ok = fread(data, 1, *length, stream) == *length && fgetc(stream) == EOF && !ferror(stream);
    return fclose(stream) == 0 && ok;
}

static int rebind(unsigned char *data, size_t length)
{
    uint32_t kind = le32(data + 12);
    uint32_t count = le32(data + 20);
    if (memcmp(data, "R4GCACHE", 8) || le32(data + 8) != 1 || (kind != 1 && kind != 2) ||
        le32(data + 16) != length || count > (kind == 1 ? MAX_RECORDS : 64) ||
        length != HEADER + count * ENTRY || le32(data + 24) != 0x80a ||
        le32(data + 28) != kind)
        return 0;

    unsigned char checksum[SHA256_DIGEST_LENGTH], prior[SHA256_DIGEST_LENGTH];
    unsigned char next[SHA256_DIGEST_LENGTH], observed[SHA256_DIGEST_LENGTH];
    memcpy(observed, data + HASH_AT, sizeof(observed));
    memset(data + HASH_AT, 0, sizeof(observed));
    if (!SHA256(data, length, checksum) || memcmp(observed, checksum, sizeof(observed)) ||
        !SHA256((const unsigned char *)old_identity, sizeof(old_identity) - 1, prior) ||
        !SHA256((const unsigned char *)new_identity, sizeof(new_identity) - 1, next) ||
        (memcmp(data + ID_AT, prior, sizeof(prior)) && memcmp(data + ID_AT, next, sizeof(next))))
        return 0;

    memcpy(data + ID_AT, next, sizeof(next));
    if (!SHA256(data, length, checksum))
        return 0;
    memcpy(data + HASH_AT, checksum, sizeof(checksum));
    return 1;
}

int main(int argc, char **argv)
{
    if (argc != 3)
        return 2;
    unsigned char data[HEADER + MAX_RECORDS * ENTRY];
    size_t length;
    if (!read_cache(argv[1], data, &length) || !rebind(data, length)) {
        fprintf(stderr, "CACHE_REBIND refused: %s\n", argv[1]);
        return 1;
    }
    int fd = open(argv[2], O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (fd < 0)
        return 1;
    FILE *stream = fdopen(fd, "wb");
    if (!stream) {
        close(fd);
        unlink(argv[2]);
        return 1;
    }
    int ok = fwrite(data, 1, length, stream) == length && !fflush(stream) && !fsync(fd);
    if (fclose(stream))
        ok = 0;
    if (!ok)
        unlink(argv[2]);
    return ok ? 0 : 1;
}
