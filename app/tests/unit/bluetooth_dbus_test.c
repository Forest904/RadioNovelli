#include "src/platform/connectivity/linux_bluetooth.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
static double seconds(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return t.tv_sec+t.tv_nsec/1e9; }
int main(int argc,char **argv)
{
    assert(argc==2 || argc==3); linux_bluetooth_t l; bt_io_t io=linux_bluetooth_io(&l); l.address=argv[1];
    atomic_bool cancel=false; bt_state_t s={0};
    if(argc==3) {
        double start=seconds(); assert(!io.read(io.context,&s,&cancel));
        assert(seconds()-start<2.5); io.close(io.context); return 0;
    }
    assert(io.read(io.context,&s,&cancel) && s.available && s.count==2);
    assert(!strcmp(s.devices[0].name,"Dispositivo senza nome"));
    const char *path="/org/bluez/hci0/dev_01_02_03_04_05_06";
    assert(!s.devices[0].sink && !s.devices[0].resolved);
    double start=seconds(); assert(!io.call(io.context,path,"Hang",100,&cancel)); assert(seconds()-start<0.8);
    atomic_store(&cancel,true);
    assert(!io.call(io.context,path,"Hang",1000,&cancel));
    atomic_store(&cancel,false);
    assert(io.call(io.context,"/org/bluez/hci0","StartDiscovery",1000,&cancel));
    memset(&s,0,sizeof(s)); assert(io.read(io.context,&s,&cancel) && s.discovering);
    assert(!strcmp(s.devices[0].name,"Cuffie studio"));
    assert(io.call(io.context,"/org/bluez/hci0","StopDiscovery",1000,&cancel));
    assert(io.call(io.context,path,"Pair",3000,&cancel));
    memset(&s,0,sizeof(s)); assert(io.read(io.context,&s,&cancel));
    assert(!strcmp(s.devices[0].name,"Alias personale"));
    assert(s.devices[0].paired && s.devices[0].resolved && s.devices[0].sink && !s.devices[0].pcm);
    assert(io.call(io.context,path,"ConnectProfile",1000,&cancel));
    memset(&s,0,sizeof(s)); assert(io.read(io.context,&s,&cancel) && s.devices[0].pcm);
    assert(io.call(io.context,path,"Disconnect",1000,&cancel));
    memset(&s,0,sizeof(s)); assert(io.read(io.context,&s,&cancel) && !s.devices[0].connected);
    assert(s.devices[1].paired && s.devices[1].connected);
    assert(io.call(io.context,path,"RemoveDevice",1000,&cancel));
    memset(&s,0,sizeof(s)); assert(io.read(io.context,&s,&cancel) && s.count==1 && s.devices[0].connected);
    assert(io.call(io.context,"/org/bluez/hci0","StartDiscovery",1000,&cancel));
    memset(&s,0,sizeof(s)); assert(!io.read(io.context,&s,&cancel)); /* receiving profile is refused */
    assert(io.call(io.context,"/org/bluez/hci0","StopDiscovery",1000,&cancel));
    memset(&s,0,sizeof(s)); assert(io.read(io.context,&s,&cancel));
    assert(io.call(io.context,path,"DelayNextPair",1000,&cancel));
    assert(!io.call(io.context,path,"Pair",100,&cancel) && l.pairing_pending);
    assert(io.call(io.context,path,"CancelPairing",1000,&cancel) && !l.pairing_pending);
    io.close(io.context);
    puts("Real D-Bus transport, agent rejection, SDP and BlueALSA snapshots: PASS");
}
