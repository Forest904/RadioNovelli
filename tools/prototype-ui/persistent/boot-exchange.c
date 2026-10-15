/* Exchange two boot directories on p10 atomically; caller verifies hashes. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

#ifndef RENAME_EXCHANGE
#define RENAME_EXCHANGE 2
#endif

int main(int argc, char **argv)
{
    if (argc != 3) return 2;
    struct stat a, b;
    if (lstat(argv[1], &a) || lstat(argv[2], &b) ||
        !S_ISDIR(a.st_mode) || !S_ISDIR(b.st_mode) || a.st_dev != b.st_dev) {
        fprintf(stderr, "boot exchange: directories missing or on different filesystems\n");
        return 1;
    }
    if (syscall(SYS_renameat2, AT_FDCWD, argv[1], AT_FDCWD, argv[2], RENAME_EXCHANGE)) {
        fprintf(stderr, "boot exchange: %s\n", strerror(errno));
        return 1;
    }
    int fd = open(argv[1], O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    int other = open(argv[2], O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    int good = fd >= 0 && other >= 0 && !fsync(fd) && !fsync(other) && !syncfs(fd);
    if (fd >= 0) close(fd);
    if (other >= 0) close(other);
    if (!good) {
        fprintf(stderr, "boot exchange: exchange succeeded but sync failed; inspect both paths\n");
        return 1;
    }
    return 0;
}
