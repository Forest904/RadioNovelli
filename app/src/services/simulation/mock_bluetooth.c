#define _POSIX_C_SOURCE 200809L
#include "src/services/simulation/mock_bluetooth.h"
#include <stdio.h>
#include <string.h>
#include <time.h>
static bool read_io(void *context,bt_state_t *state,atomic_bool *cancel)
{ (void)cancel; *state=((mock_bluetooth_t *)context)->state; return true; }
static bool command(void *context,const char *path,const char *method,unsigned timeout,atomic_bool *cancel)
{
    (void)timeout; mock_bluetooth_t *m=context;
    const struct timespec delay={0,20000000};
    for(unsigned i=0;i<20;i++) { if(atomic_load(cancel)) return false; nanosleep(&delay,NULL); }
    if(!strcmp(method,"StartDiscovery")) {
        m->state.discovering=true;
        bt_device_t d={0}; snprintf(d.path,sizeof(d.path),"/org/bluez/hci0/dev_01_02_03_04_05_06");
        snprintf(d.address,sizeof(d.address),"01:02:03:04:05:06"); snprintf(d.name,sizeof(d.name),"Cuffie demo PC");
        if(bt_find(&m->state,d.path)<0) bt_upsert(&m->state,&d);
        return true;
    }
    if(!strcmp(method,"StopDiscovery")) { m->state.discovering=false; return true; }
    int i=bt_find(&m->state,path); if(i<0) return false;
    bt_device_t *d=&m->state.devices[i];
    if(!strcmp(method,"Pair")) { d->paired=true; d->resolved=true; d->sink=true; }
    else if(!strcmp(method,"ConnectProfile")) { d->connected=true; d->pcm=true; }
    else if(!strcmp(method,"Disconnect")) { d->connected=false; d->pcm=false; }
    else if(!strcmp(method,"RemoveDevice")) { memmove(d,d+1,(m->state.count-(unsigned)i-1)*sizeof(*d)); --m->state.count; }
    else if(strcmp(method,"CancelPairing")) return false;
    return true;
}
static void close_io(void *context) { (void)context; }
bt_io_t mock_bluetooth_io(mock_bluetooth_t *m)
{ memset(m,0,sizeof(*m)); m->state.available=true; return (bt_io_t){m,read_io,command,close_io}; }
