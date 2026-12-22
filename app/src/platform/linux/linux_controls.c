#define _POSIX_C_SOURCE 200809L
#include "src/platform/linux/linux_controls.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

bool linux_controls_open(linux_controls_t *s, input_t *input)
{
    *s=(linux_controls_t){.fd={-1,-1,-1},.input=input};
    const char *names[]={"rotary-left","rotary-right","RadioNovelli controls"};
    DIR *directory=opendir("/dev/input");
    if(!directory) { perror("controls directory"); return false; }
    struct dirent *entry;
    bool good=true;
    while(good && (entry=readdir(directory))) {
        if(strncmp(entry->d_name,"event",5)!=0) continue;
        char path[320],name[256]={0};
        snprintf(path,sizeof(path),"/dev/input/%s",entry->d_name);
        int fd=open(path,O_RDONLY|O_NONBLOCK|O_CLOEXEC);
        if(fd<0) continue;
        int index=-1;
        if(ioctl(fd,EVIOCGNAME(sizeof(name)),name)>=0)
            for(int i=0;i<3;++i) if(strcmp(name,names[i])==0) index=i;
        if(index<0) { close(fd); continue; }
        unsigned char bits[(KEY_MAX+8)/8]={0};
        int clock=CLOCK_MONOTONIC;
        unsigned long request=index==2?EVIOCGBIT(EV_KEY,sizeof(bits)):EVIOCGBIT(EV_REL,sizeof(bits));
        bool capabilities=ioctl(fd,request,bits)>=0;
        if(index==2) capabilities=capabilities && (bits[KEY_POWER/8]&(1u<<(KEY_POWER%8))) &&
            (bits[KEY_MUTE/8]&(1u<<(KEY_MUTE%8)));
        else capabilities=capabilities && (bits[REL_DIAL/8]&(1u<<(REL_DIAL%8)));
        if(s->fd[index]>=0 || !capabilities || ioctl(fd,EVIOCSCLOCKID,&clock)<0) {
            fprintf(stderr,"Invalid/duplicate controls: %s\n",name);
            close(fd); good=false; break;
        }
        s->fd[index]=fd;
        printf("UI_CONTROLS path=%s name=%s clock=monotonic\n",path,name);
    }
    closedir(directory);
    for(int i=0;i<3;++i) if(s->fd[i]<0) good=false;
    if(!good) { linux_controls_close(s); fprintf(stderr,"Required controls missing or invalid\n"); }
    return good;
}
void linux_controls_poll(linux_controls_t *s)
{
    for(int device=0;device<3 && !s->failed;++device) {
        /* Bound each batch so a busy encoder cannot starve rendering or stop. */
        for(unsigned n=0;n<64;++n) {
            struct input_event e;
            ssize_t bytes=read(s->fd[device],&e,sizeof(e));
            if(bytes<0 && (errno==EAGAIN || errno==EINTR)) break;
            if(bytes!=(ssize_t)sizeof(e) || (e.type==EV_SYN && e.code==SYN_DROPPED)) {
                s->failed=true; input_cancel(s->input);
                fprintf(stderr,"Controls stream lost; pending gestures cancelled\n"); break;
            }
            uint32_t now=(uint32_t)((uint64_t)e.input_event_sec*1000+e.input_event_usec/1000);
            if(device<2 && e.type==EV_REL && e.code==REL_DIAL) {
                /* U06 live: left encoder reports negative clockwise;
                 * right encoder already reports positive clockwise. */
                int delta=e.value;
                if(device==0) delta=(int)(-(int64_t)e.value>INT32_MAX?INT32_MAX:-(int64_t)e.value);
                input_rotate(s->input,device==0?INPUT_LEFT:INPUT_RIGHT,delta,now);
            }
            if(device==2 && e.type==EV_KEY && (e.value==0 || e.value==1)) {
                if(e.code==KEY_POWER) input_key(s->input,INPUT_POWER_KEY,e.value!=0,now);
                if(e.code==KEY_MUTE) input_key(s->input,INPUT_MUTE_KEY,e.value!=0,now);
            }
        }
    }
}
bool linux_controls_close(linux_controls_t *s)
{
    input_cancel(s->input);
    for(int i=0;i<3;++i) {
        if(s->fd[i]>=0 && close(s->fd[i])<0) s->failed=true;
        s->fd[i]=-1;
    }
    return !s->failed;
}
