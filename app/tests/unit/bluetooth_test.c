#define _POSIX_C_SOURCE 200809L
#include "src/platform/connectivity/bluetooth_worker.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
typedef struct {
    bt_state_t state;
    atomic_bool entered,closed;
    bool fail,late,cleanup_fail,stuck_connected;
    unsigned pair,disconnect,remove,start,stop;
} fixture_t;
static void nap(void) { struct timespec t={0,10000000}; nanosleep(&t,NULL); }
static bool read_io(void *p,bt_state_t *s,atomic_bool *cancel) { (void)cancel; *s=((fixture_t *)p)->state; return s->available; }
static bool call_io(void *p,const char *path,const char *method,unsigned timeout,atomic_bool *cancel)
{
    fixture_t *f=p; assert(timeout<=45000); atomic_store(&f->entered,true);
    int i=bt_find(&f->state,path);
    if(!strcmp(method,"StartDiscovery")) { f->start++; f->state.discovering=true; return true; }
    if(!strcmp(method,"StopDiscovery")) { f->stop++; f->state.discovering=false; return !f->cleanup_fail; }
    assert(i==0); /* Every mutation must remain scoped to selected device. */
    if(!strcmp(method,"Pair")) {
        f->pair++;
        if(f->late) { while(!atomic_load(cancel)) nap(); }
        if(f->fail) return false;
        f->state.devices[0].paired=true; f->state.devices[0].connected=true;
        f->state.devices[0].resolved=true; return true;
    }
    if(!strcmp(method,"ConnectProfile")) {
        if(f->fail) return false;
        f->state.devices[0].connected=true; f->state.devices[0].resolved=true; f->state.devices[0].pcm=true; return true;
    }
    if(!strcmp(method,"CancelPairing")) return true;
    if(!strcmp(method,"Disconnect")) { f->disconnect++; if(!f->stuck_connected) f->state.devices[0].connected=false; f->state.devices[0].pcm=false; return !f->cleanup_fail; }
    if(!strcmp(method,"RemoveDevice")) { f->remove++; f->state.devices[0]=f->state.devices[1]; f->state.count=1; return true; }
    assert(false); return false;
}
static void close_io(void *p) { atomic_store(&((fixture_t *)p)->closed,true); }
static void settle(bluetooth_t *b)
{
    for(unsigned n=0;n<300;n++) { nap(); bluetooth_poll(b); if(!b->state.busy && b->state.revision) return; }
    assert(!"worker stalled");
}
static void init(fixture_t *f,bluetooth_t *b)
{
    memset(f,0,sizeof(*f)); f->state.available=true; f->state.count=2;
    snprintf(f->state.devices[0].path,128,"/selected"); f->state.devices[0].sink=true;
    snprintf(f->state.devices[1].path,128,"/foreign"); f->state.devices[1].paired=true; f->state.devices[1].connected=true;
    assert(bluetooth_init(b,(bt_io_t){f,read_io,call_io,close_io})); settle(b);
}
static void run(bluetooth_t *b,bt_action_t a) { bt_port_t p=bluetooth_port(b); assert(p.request(p.context,a,"/selected")); settle(b); }
int main(void)
{
    bt_state_t connection={.available=true,.count=1};
    assert(!strcmp(bt_connection_status(NULL),"Non disponibile"));
    assert(!strcmp(bt_connection_status(&connection),"Non connesso"));
    connection.devices[0]=(bt_device_t){.connected=true,.sink=true};
    assert(!strcmp(bt_connection_status(&connection),"Connessione audio in attesa"));
    connection.devices[0].resolved=connection.devices[0].pcm=true;
    assert(!strcmp(bt_connection_status(&connection),"Cuffie connesse"));
    connection.devices[0].connected=false;
    assert(!strcmp(bt_connection_status(&connection),"Non connesso"));
    bt_state_t s={0}; bt_device_t d={0}; snprintf(d.path,128,"/one"); snprintf(d.address,18,"01:02:03:04:05:06");
    bt_upsert(&s,&d); assert(s.count==1 && !strcmp(s.devices[0].name,"Dispositivo senza nome"));
    snprintf(d.name,96,"Cuffie"); bt_upsert(&s,&d); assert(s.count==1 && !strcmp(s.devices[0].name,"Cuffie"));
    snprintf(d.path,128,"/renamed"); bt_upsert(&s,&d); assert(s.count==1);
    memset(d.name,'a',94); d.name[94]=(char)0xc3; d.name[95]=0;
    bt_upsert(&s,&d); assert(strlen(s.devices[0].name)==94);
    for(unsigned i=0;i<BT_MAX_DEVICES+10;i++) { snprintf(d.path,128,"/device%u",i); snprintf(d.address,18,"%u",i); bt_upsert(&s,&d); }
    assert(s.count==BT_MAX_DEVICES && s.truncated);
    assert(bt_agent_allows(":1.1",":1.1","/one","/one","RequestAuthorization",NULL,true,false));
    assert(!bt_agent_allows(":1.1",":1.2","/one","/one","RequestAuthorization",NULL,true,false));
    assert(!bt_agent_allows(":1.1",":1.1","/one","/other","RequestAuthorization",NULL,true,false));
    assert(!bt_agent_allows(":1.1",":1.1","/one","/one","RequestConfirmation",NULL,true,false));
    assert(!bt_agent_allows(":1.1",":1.1","/one","/one","AuthorizeService","phone",true,false));
    assert(!bt_agent_allows(":1.1",":1.1","/one","/one","RequestAuthorization",NULL,true,true));
    fixture_t f; bluetooth_t b;
    init(&f,&b); bt_port_t idle=bluetooth_port(&b); assert(!idle.request(idle.context,BT_CANCEL,NULL));
    assert(!idle.request(idle.context,(bt_action_t)999,NULL)); assert(!idle.request(idle.context,BT_PAIR,NULL));
    run(&b,BT_PAIR); assert(b.state.phase==BT_IDLE && f.pair==1); /* UUID absent until SDP allowed */
    run(&b,BT_CONNECT); assert(b.state.devices[0].pcm);
    run(&b,BT_DISCONNECT); assert(!b.state.devices[0].connected && b.state.devices[1].connected);
    run(&b,BT_CONNECT); run(&b,BT_FORGET); assert(f.remove==1 && b.state.count==1 && b.state.devices[0].connected);
    run(&b,BT_CONNECT); assert(b.state.phase==BT_ABSENT);
    assert(bluetooth_close(&b) && atomic_load(&f.closed));
    init(&f,&b); f.fail=true; run(&b,BT_PAIR); assert(b.state.phase==BT_ERROR && !b.state.devices[0].paired); assert(bluetooth_close(&b));
    init(&f,&b); f.state.devices[0].sink=false; run(&b,BT_PAIR); assert(b.state.phase==BT_ERROR && b.state.devices[0].paired && !b.state.devices[0].connected); assert(bluetooth_close(&b));
    init(&f,&b); f.late=true;
    bt_port_t p=bluetooth_port(&b); assert(p.request(p.context,BT_PAIR,"/selected"));
    while(!atomic_load(&f.entered)) nap();
    assert(p.request(p.context,BT_CANCEL,NULL)); assert(!p.request(p.context,BT_FORGET,"/foreign")); settle(&b);
    assert(b.state.phase==BT_CANCELLED && b.state.devices[0].paired && !b.state.devices[0].connected && b.state.devices[1].connected);
    assert(bluetooth_close(&b));
    init(&f,&b); p=bluetooth_port(&b); assert(p.request(p.context,BT_SCAN,NULL));
    while(!atomic_load(&f.entered)) nap();
    assert(p.request(p.context,BT_CANCEL,NULL)); settle(&b); assert(f.start==1 && f.stop==1); assert(bluetooth_close(&b));
    init(&f,&b); f.fail=true; f.cleanup_fail=true; run(&b,BT_PAIR);
    assert(b.state.cleanup_failed); p=bluetooth_port(&b); assert(!p.request(p.context,BT_SCAN,NULL)); assert(!bluetooth_close(&b));
    init(&f,&b); f.state.devices[0].sink=false; f.stuck_connected=true; run(&b,BT_PAIR);
    assert(b.state.cleanup_failed); assert(!bluetooth_close(&b)); /* ACK alone is not cleanup proof. */
    init(&f,&b); f.state.devices[0].connected=true; f.fail=true; run(&b,BT_PAIR);
    assert(f.disconnect==0 && b.state.devices[0].connected); assert(bluetooth_close(&b));
    init(&f,&b); f.late=true; p=bluetooth_port(&b); assert(p.request(p.context,BT_PAIR,"/selected"));
    while(!atomic_load(&f.entered)) nap();
    assert(bluetooth_close(&b)); assert(f.state.devices[0].paired && !f.state.devices[0].connected && f.state.devices[1].connected);
    init(&f,&b); f.state.available=false; run(&b,BT_REFRESH); assert(b.state.phase==BT_UNAVAILABLE); assert(bluetooth_close(&b));
    puts("Bluetooth states, scoped agent, cancellation/late bond, foreign connection and cleanup: PASS");
}
