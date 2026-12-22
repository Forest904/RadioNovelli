#define _POSIX_C_SOURCE 200809L
#include "src/platform/linux/board_port.h"
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
static const char *const names[]={"amp_power","amp_fault","amp_unmute",
    "speaker_l","speaker_r","dab_enable","dab_power","dab_reset_n","dvd_power"};
bool board_observe(const char *snapshot,board_control_t control,unsigned *value)
{
    if(control<0 || control>=BOARD_CONTROL_COUNT || !snapshot || !value) return false;
    char needle[64]; snprintf(needle,sizeof(needle),"|ram-%s",names[control]);
    bool found=false; unsigned observed=0;
    for(const char *line=snapshot;*line;) {
        const char *end=strchr(line,'\n'); if(!end) end=line+strlen(line);
        const char *match=strstr(line,needle);
        if(match && match<end) {
            const char *tail=match+strlen(needle);
            if(tail<end && (*tail==' ' || *tail==')')) {
                while(tail<end && *tail==' ') ++tail;
                if(tail>=end || *tail++!=')') return false;
                while(tail<end && *tail==' ') ++tail;
                if(end-tail<6 || strncmp(tail,"out ",4)) return false;
                tail+=4; while(tail<end && *tail==' ') ++tail;
                if(end-tail<2) return false;
                if(!strncmp(tail,"hi",2)) observed=1;
                else if(!strncmp(tail,"lo",2)) observed=0;
                else return false;
                tail+=2;
                while(tail<end && *tail==' ') ++tail;
                if(tail!=end) return false; /* Unexpected polarity/format is not confirmation. */
                if(found) return false;
                found=true;
            }
        }
        line=*end?end+1:end;
    }
    if(found) *value=observed;
    return found;
}
bool board_read(board_control_t control,unsigned *value)
{
    char snapshot[16384];
    FILE *file=fopen("/sys/kernel/debug/gpio","r");
    if(!file) return false;
    size_t n=fread(snapshot,1,sizeof(snapshot)-1,file);
    bool ok=!ferror(file) && feof(file);
    fclose(file); snapshot[n]=0;
    return ok && board_observe(snapshot,control,value);
}
bool board_request(board_control_t control,unsigned value)
{
    if(control<0 || control>=BOARD_CONTROL_COUNT || value>1) return false;
    int fd=open("/run/board.fifo",O_WRONLY|O_NONBLOCK|O_CLOEXEC);
    if(fd<0) return false;
    char command[64]; int n=snprintf(command,sizeof(command),"%s %u\n",names[control],value);
    bool ok=write(fd,command,(size_t)n)==n;
    close(fd); return ok;
}
