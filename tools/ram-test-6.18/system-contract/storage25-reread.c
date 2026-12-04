/* Re-read the identified eMMC table after all filesystems have been unmounted. */
#include <fcntl.h>
#include <linux/fs.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <unistd.h>

int main(void)
{
    int fd = open("/dev/mmcblk2", O_RDONLY | O_CLOEXEC);
    if (fd < 0) {
        perror("open eMMC");
        return 1;
    }
    int result = ioctl(fd, BLKRRPART);
    if (result < 0)
        perror("reread eMMC partitions");
    int closed = close(fd);
    return result < 0 || closed < 0;
}
