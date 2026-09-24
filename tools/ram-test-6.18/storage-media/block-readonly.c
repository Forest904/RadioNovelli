/* Set and verify Linux block-device read-only state without opening for write. */
#include <errno.h>
#include <fcntl.h>
#include <linux/fs.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    int fd, requested = 1, observed = 0;

    if (argc != 2) {
        fprintf(stderr, "usage: block-readonly DEVICE\n");
        return 2;
    }
    fd = open(argv[1], O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) {
        perror(argv[1]);
        return errno == ENOMEDIUM ? 3 : 1;
    }
    if (ioctl(fd, BLKROSET, &requested) < 0) {
        perror("BLKROSET");
        close(fd);
        return 1;
    }
    if (ioctl(fd, BLKROGET, &observed) < 0) {
        perror("BLKROGET");
        close(fd);
        return 1;
    }
    close(fd);
    if (observed != 1) {
        fprintf(stderr, "ERROR: %s did not remain read-only\n", argv[1]);
        return 1;
    }
    printf("BLOCK_READONLY device=%s ro=1\n", argv[1]);
    return 0;
}
