#define _GNU_SOURCE
#include "src/platform/audio/jack_input.h"
#include "src/platform/workers/thread_reap.h"
#include <tinyalsa/mixer.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>

#define REGMAP "/sys/kernel/debug/regmap/2-0010/"
static bool matches(const char *path,const char *expected)
{
    char line[64];
    FILE *file=fopen(path,"r");
    if(!file) return false;
    bool ok=fgets(line,sizeof(line),file)!=NULL;
    fclose(file);
    if(!ok) return false;
    line[strcspn(line,"\n")]=0;
    return !strcmp(line,expected);
}
static int read_register(int fd,unsigned addr)
{
    /* Regmap formats each byte register as "02: 40\n". */
    char row[8]={0};
    unsigned reg,value;
    if(pread(fd,row,7,7*addr)!=7 || sscanf(row,"%x: %x",&reg,&value)!=2 || reg!=addr) return -1;
    return (int)value;
}
static void *monitor(void *context)
{
    jack_input_t *j=context;
    if(!matches("/sys/block/mmcblk2/device/cid","150100384753443452137d1358903400") ||
       !matches(REGMAP "name","max98088")) return NULL;
    int fd=open(REGMAP "registers",O_RDONLY|O_CLOEXEC);
    struct mixer *m=mixer_open(0);
    struct mixer_ctl *ctl=m?mixer_get_ctl_by_name(m,"Jack Detection Switch"):NULL;
    bool changed=false;
    int stable=-1,count=0;
    if(fd>=0 && ctl) {
        FILE *regs=fopen(REGMAP "registers","r");
        unsigned addr,value; int bias=-1;
        if(regs) {
            while(fscanf(regs,"%x: %x",&addr,&value)==2) if(addr==0x4e) { bias=(int)value; break; }
            fclose(regs);
        }
        int initial=mixer_ctl_get_value(ctl,0);
        if(bias>=0 && !(bias&1) && initial==0) changed=mixer_ctl_set_value(ctl,0,1)==0;
        if(bias>=0 && !(bias&1) && (changed || initial==1) && mixer_ctl_get_value(ctl,0)==1) {
            while(!atomic_load(&j->stop)) {
                int value=read_register(fd,2);
                int sample=value<0?-1:((value&0xc0)==0?1:(value&0xc0)==0x40?0:-1);
                if(sample!=stable) { stable=sample; count=0; }
                if(++count>=3) {
                    if(atomic_exchange(&j->state,stable)!=stable)
                        fprintf(stderr,"JACK_DETECT inserted=%d raw=%02x\n",stable,value);
                    count=3;
                }
                struct timespec pause={0,100000000}; nanosleep(&pause,NULL);
            }
        }
    }
    if(changed && (mixer_ctl_set_value(ctl,0,0) || mixer_ctl_get_value(ctl,0)!=0))
        fprintf(stderr,"JACK_DETECT cleanup unconfirmed\n");
    if(m) mixer_close(m);
    if(fd>=0) close(fd);
    atomic_store(&j->state,-1);
    return NULL;
}
void jack_input_open(jack_input_t *j,bool enabled)
{
    *j=(jack_input_t){0};
    atomic_init(&j->state,-1);
    atomic_init(&j->stop,false);
    j->started=enabled && pthread_create(&j->thread,NULL,monitor,j)==0;
}
bool jack_input_close(jack_input_t *j)
{
    atomic_store(&j->stop,true);
    return !j->started || radio_thread_reap(j->thread,2000);
}
