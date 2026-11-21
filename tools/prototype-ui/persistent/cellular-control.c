#define _POSIX_C_SOURCE 200809L
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
/* A FIFO write is a request, never an acknowledgement. Confirm physical
 * levels owned by boardctl through debugfs before proceeding with timings. */
int main(int argc,char **argv)
{
    static const char *const names[]={"cellular_3v8","cellular_usb_vbus","cellular_on_off","cellular_hw_shutdown"};
    if(argc!=3 || strlen(argv[2])!=1 || (argv[2][0]!='0' && argv[2][0]!='1')) return 2;
    unsigned i; for(i=0;i<4 && strcmp(argv[1],names[i]);++i) {}
    if(i==4) return 2;
    int fd=open("/run/board.fifo",O_WRONLY|O_NONBLOCK|O_CLOEXEC); if(fd<0) return 1;
    char command[80]; int n=snprintf(command,sizeof(command),"%s %s\n",argv[1],argv[2]);
    ssize_t wrote=write(fd,command,(size_t)n); close(fd); if(wrote!=n) return 1;
    /* gpiolib prints consumer labels in a 20-column field. Long boardctl
     * labels are truncated there, including usb_vbus and hw_shutdown. */
    char needle[80]; snprintf(needle,sizeof(needle),"|ram-%.16s",argv[1]);
    for(unsigned attempt=0;attempt<100;++attempt) {
        FILE *f=fopen("/sys/kernel/debug/gpio","r"); if(!f) return 1;
        char line[512]; unsigned found=0,good=0;
        while(fgets(line,sizeof(line),f)) {
            char *p=strstr(line,needle); if(!p) continue;
            p+=strlen(needle); if(*p!=' ' && *p!=')') continue;
            ++found;
            while(*p==' ') ++p;
            if(*p++!=')') continue;
            while(*p==' ') ++p;
            char direction[16],level[16],extra;
            if(sscanf(p,"%15s %15s %c",direction,level,&extra)==2 && !strcmp(direction,"out") &&
                !strcmp(level,argv[2][0]=='1'?"hi":"lo")) ++good;
        }
        fclose(f); if(found==1 && good==1) return 0;
        const struct timespec pause={0,10000000}; nanosleep(&pause,NULL);
    }
    return 1;
}
