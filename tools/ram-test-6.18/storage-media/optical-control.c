/* Minimal read-only/status and media-control utility for the RAM bring-up. */
#include <errno.h>
#include <fcntl.h>
#include <linux/cdrom.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

static const char *drive_status_name(int status)
{
    switch (status) {
    case CDS_NO_INFO: return "no-info";
    case CDS_NO_DISC: return "no-disc";
    case CDS_TRAY_OPEN: return "tray-open";
    case CDS_DRIVE_NOT_READY: return "not-ready";
    case CDS_DISC_OK: return "disc-ok";
    default: return "unknown";
    }
}

static const char *disc_status_name(int status)
{
    switch (status) {
    case CDS_NO_INFO: return "no-info";
    case CDS_NO_DISC: return "no-disc";
    case CDS_AUDIO: return "audio";
    case CDS_DATA_1: return "data-mode1";
    case CDS_DATA_2: return "data-mode2";
    case CDS_XA_2_1: return "xa-mode2-form1";
    case CDS_XA_2_2: return "xa-mode2-form2";
    case CDS_MIXED: return "mixed";
    default: return "unknown";
    }
}

static int report_status(int fd)
{
    int capabilities = ioctl(fd, CDROM_GET_CAPABILITY, 0);
    int drive = ioctl(fd, CDROM_DRIVE_STATUS, CDSL_CURRENT);
    int disc = ioctl(fd, CDROM_DISC_STATUS, 0);
    if (capabilities < 0) {
        perror("CDROM_GET_CAPABILITY");
        return 1;
    }
    printf("capabilities=0x%x eject=%d close_tray=%d drive_status=%s(%d)",
           capabilities, !!(capabilities & CDC_OPEN_TRAY),
           !!(capabilities & CDC_CLOSE_TRAY), drive_status_name(drive), drive);
    if (disc < 0)
        printf(" disc_status=error(%s)\n", strerror(errno));
    else
        printf(" disc_status=%s(%d)\n", disc_status_name(disc), disc);
    return drive < 0 ? 1 : 0;
}

int main(int argc, char **argv)
{
    const char *command = argc > 1 ? argv[1] : "status";
    const char *device = argc > 2 ? argv[2] : "/dev/sr0";
    int fd = open(device, O_RDONLY | O_NONBLOCK);
    if (fd < 0) {
        perror(device);
        return 1;
    }
    int rc = 0;
    if (!strcmp(command, "status")) {
        rc = report_status(fd);
    } else if (!strcmp(command, "eject")) {
        if (ioctl(fd, CDROM_LOCKDOOR, 0) && errno != ENOSYS)
            perror("CDROM_LOCKDOOR");
        if (ioctl(fd, CDROMEJECT, 0)) {
            perror("CDROMEJECT");
            rc = 1;
        } else {
            puts("eject=ok");
        }
    } else if (!strcmp(command, "close")) {
        if (ioctl(fd, CDROMCLOSETRAY, 0)) {
            perror("CDROMCLOSETRAY");
            rc = 1;
        } else {
            puts("close=ok");
        }
    } else {
        fprintf(stderr, "usage: %s {status|eject|close} [/dev/sr0]\n", argv[0]);
        rc = 2;
    }
    close(fd);
    return rc;
}
