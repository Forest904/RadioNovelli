/* Minimal read-only/status and media-control utility for the RAM bring-up. */
#include <errno.h>
#include <fcntl.h>
#include <linux/cdrom.h>
#include <scsi/sg.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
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

/* Explicit diagnostic only: no START STOP UNIT, load, eject or media writes.
 * Preserve autosense from the command that failed, before another ioctl can
 * consume Unit Attention. A successful ioctl is not successful SCSI status. */
static int mmc_command(int fd, unsigned char opcode, unsigned length)
{
    unsigned char cdb[6]={opcode,0,0,0,(unsigned char)length,0};
    unsigned char data[96]={0}, sense[64]={0};
    sg_io_hdr_t io={.interface_id='S', .cmd_len=sizeof(cdb), .cmdp=cdb,
        .dxfer_direction=length?SG_DXFER_FROM_DEV:SG_DXFER_NONE,
        .dxfer_len=length, .dxferp=data, .mx_sb_len=sizeof(sense),
        .sbp=sense, .timeout=5000};
    errno=0;
    int rc=ioctl(fd,SG_IO,&io), error=rc<0?errno:0;
    printf("MMC opcode=%02x rc=%d errno=%d status=%02x host=%04x driver=%04x resid=%d duration_ms=%u sense=",
        opcode,rc,error,io.status,io.host_status,io.driver_status,io.resid,io.duration);
    for(unsigned i=0;i<io.sb_len_wr && i<sizeof(sense);++i) printf("%02x",sense[i]);
    printf(" data=");
    if(rc==0 && io.resid>=0 && (unsigned)io.resid<=length)
        for(unsigned i=0;i<length-(unsigned)io.resid;++i) printf("%02x",data[i]);
    puts("");
    unsigned key=0,asc=0,ascq=0;
    int valid=0;
    if(io.sb_len_wr>=14 && ((sense[0]&0x7f)==0x70 || (sense[0]&0x7f)==0x71)) {
        key=sense[2]&15; asc=sense[12]; ascq=sense[13]; valid=1;
    } else if(io.sb_len_wr>=4 && ((sense[0]&0x7f)==0x72 || (sense[0]&0x7f)==0x73)) {
        key=sense[1]&15; asc=sense[2]; ascq=sense[3]; valid=1;
    }
    printf("MMC_SENSE valid=%d key=%02x asc=%02x ascq=%02x\n",valid,key,asc,ascq);
    return rc<0 || (io.info&SG_INFO_OK_MASK)!=SG_INFO_OK || io.status || io.host_status || io.driver_status;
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
    if (!strcmp(command, "monitor")) {
        /* Explicit, bounded insertion observation with one open descriptor.
         * No status ioctl before TUR: preserve the first command's autosense.
         * No retries hidden by a final successful sample, no power/load/eject. */
        for(unsigned sample=0;sample<20;++sample) {
            struct timespec now;
            clock_gettime(CLOCK_MONOTONIC,&now);
            printf("MMC_SAMPLE index=%u monotonic_ms=%llu\n",sample,
                (unsigned long long)now.tv_sec*1000+(unsigned long long)now.tv_nsec/1000000);
            if(mmc_command(fd,0x00,0)) rc=1;
            if(sample==0 && mmc_command(fd,0x12,96)) rc=1;
            if(report_status(fd)) rc=1;
            fflush(stdout);
            if(sample<19) { struct timespec delay={1,0}; nanosleep(&delay,NULL); }
        }
    } else if (!strcmp(command, "mmc")) {
        /* TUR first records the original sense; INQUIRY identifies the drive. */
        rc=mmc_command(fd,0x00,0);
        if(mmc_command(fd,0x12,96)) rc=1;
        if(report_status(fd)) rc=1;
    } else if (!strcmp(command, "status")) {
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
        fprintf(stderr, "usage: %s {status|mmc|monitor|eject|close} [/dev/sr0]\n", argv[0]);
        rc = 2;
    }
    close(fd);
    return rc;
}
