#define _GNU_SOURCE
#include "src/platform/connectivity/cellular_linux.h"
#include "src/core/system/form.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
static unsigned wifi_closes,wifi_requests;
static bool wifi_fail;
void linux_wifi_init(linux_wifi_t *w) { memset(w,0,sizeof(*w)); }
bool linux_wifi_close(linux_wifi_t *w) { (void)w; ++wifi_closes; return !wifi_fail; }
bool linux_wifi_poll(linux_wifi_t *w) { (void)w; return false; }
static bool wifi_request(void *c,wifi_action_t a,const wifi_network_t *n,const char *p)
{ (void)c; (void)a; (void)n; (void)p; ++wifi_requests; return true; }
wifi_port_t linux_wifi_port(linux_wifi_t *w) { return (wifi_port_t){w,wifi_request}; }
static void wait_done(cellular_linux_t *c)
{
    for(unsigned i=0;i<2000 && c->running;++i) {
        cellular_linux_poll(c); const struct timespec t={0,1000000}; nanosleep(&t,NULL);
    }
    assert(!c->running);
}
static void action(cellular_linux_t *c,cellular_action_t a,const char *v)
{ cellular_port_t p=cellular_linux_port(c); assert(p.request(p.context,a,v)); wait_done(c); }
int main(int argc,char **argv)
{
    if(argc==2) {
        FILE *f=fopen(getenv("CELL_TEST_LOG"),"a"); assert(f); fprintf(f,"%s\n",argv[1]); fclose(f);
        if(!strcmp(argv[1],"pin") || !strcmp(argv[1],"apn")) {
            char secret[110]; assert(fgets(secret,sizeof(secret),stdin));
            assert(!strcmp(argv[1],"pin")? !strcmp(secret,"1234\n"):!strcmp(secret,"test.apn\n"));
        }
        if(!strcmp(argv[1],"on")) { const struct timespec t={0,80000000}; nanosleep(&t,NULL); }
        if(!strcmp(argv[1],"off") && getenv("CELL_TEST_SLOW_OFF")) {
            const struct timespec delay={5,500000000}; nanosleep(&delay,NULL);
        }
        const char *fail=getenv("CELL_TEST_FAIL");
        if(fail && !strcmp(fail,argv[1])) return 1;
        const char *sim=getenv("CELL_TEST_SIM");
        if(sim && !strcmp(argv[1],"probe")) return atoi(sim);
        return 0;
    }
    char log[]="/tmp/cellular-test-XXXXXX"; int fd=mkstemp(log); assert(fd>=0); close(fd);
    setenv("CELL_TEST_LOG",log,1);
    assert(cellular_apn_valid("test.apn") && !cellular_apn_valid("a\";reboot") && !cellular_apn_valid("a\nb"));
    assert(cellular_pin_valid("1234") && !cellular_pin_valid("12") && !cellular_pin_valid("12a4"));
    assert(form_validate(FORM_PIN,"1234")==FORM_VALID && form_validate(FORM_APN,"a b")!=FORM_VALID);
    linux_wifi_t w; linux_wifi_init(&w); cellular_linux_t c; cellular_linux_init(&c,&w);
    assert(!c.owned && c.state.wifi_selected && !c.running);
    cellular_port_t p=cellular_linux_port(&c); wifi_port_t wp=cellular_wifi_port(&c);
    assert(cellular_action_available(&c.state,CELL_ENABLE));
    assert(!cellular_action_available(&c.state,CELL_DISABLE));
    assert(!cellular_action_available(&c.state,CELL_CONNECT));
    action(&c,CELL_DISABLE,NULL);
    assert(c.state.wifi_selected && c.state.phase==CELL_WIFI && wifi_closes==0);
    assert(wp.request(wp.context,WIFI_SCAN,NULL,NULL) && wifi_requests==1);
    action(&c,CELL_SET_APN,"test.apn");
    action(&c,CELL_ENABLE,NULL);
    assert(c.state.phase==CELL_REGISTERED && c.owned && !c.state.wifi_selected && wifi_closes==1);
    assert(!cellular_action_available(&c.state,CELL_ENABLE));
    assert(cellular_action_available(&c.state,CELL_CONNECT));
    assert(!wp.request(wp.context,WIFI_SCAN,NULL,NULL) && wifi_requests==1);
    action(&c,CELL_CONNECT,NULL); assert(c.state.phase==CELL_ONLINE);
    assert(!strcmp(c.state.message,"Dati mobili connessi tramite LTE"));
    cellular_state_t online=c.state;
    c.next_status=0; cellular_linux_poll(&c);
    assert(c.running && !memcmp(&online,&c.state,sizeof(online)));
    wait_done(&c); assert(!memcmp(&online,&c.state,sizeof(online)));
    assert(!cellular_action_available(&c.state,CELL_CONNECT));
    setenv("CELL_TEST_FAIL","status",1); c.next_status=0;
    cellular_linux_poll(&c); wait_done(&c);
    assert(c.state.phase==CELL_ERROR && !c.owned);
    unsetenv("CELL_TEST_FAIL"); action(&c,CELL_USE_WIFI,NULL);
    assert(c.state.wifi_selected && wp.request(wp.context,WIFI_SCAN,NULL,NULL));
    setenv("CELL_TEST_SIM","10",1); action(&c,CELL_ENABLE,NULL); assert(c.state.phase==CELL_PIN);
    unsetenv("CELL_TEST_SIM"); action(&c,CELL_SUBMIT_PIN,"1234");
    assert(c.state.phase==CELL_REGISTERED && c.pin_attempted && !c.pin[0]);
    assert(!p.request(p.context,CELL_SUBMIT_PIN,"1234"));
    action(&c,CELL_DISABLE,NULL);
    setenv("CELL_TEST_SIM","15",1); action(&c,CELL_ENABLE,NULL);
    assert(c.state.phase==CELL_PIN_LIMIT && !p.request(p.context,CELL_SUBMIT_PIN,"1234"));
    unsetenv("CELL_TEST_SIM"); action(&c,CELL_DISABLE,NULL);
    /* Cancellation waits for the in-flight power operation, then cleans up. */
    assert(p.request(p.context,CELL_ENABLE,NULL));
    const struct timespec pause={0,30000000}; nanosleep(&pause,NULL);
    assert(p.request(p.context,CELL_CANCEL,NULL)); wait_done(&c);
    assert(!c.owned && c.state.phase==CELL_OFF);
    setenv("CELL_TEST_SIM","13",1); action(&c,CELL_ENABLE,NULL);
    assert(c.state.phase==CELL_ROAMING); unsetenv("CELL_TEST_SIM");
    setenv("CELL_TEST_FAIL","off",1); action(&c,CELL_DISABLE,NULL);
    assert(c.owned && c.state.phase==CELL_FAULT && !p.request(p.context,CELL_ENABLE,NULL));
    unsetenv("CELL_TEST_FAIL"); assert(!cellular_linux_close(&c)); /* fault stays latched */
    assert(!c.owned);
    cellular_linux_init(&c,&w); wifi_fail=true; action(&c,CELL_ENABLE,NULL);
    assert(c.state.phase==CELL_FAULT && !c.owned); wifi_fail=false;
    cellular_linux_init(&c,&w);
    action(&c,CELL_ENABLE,NULL); action(&c,CELL_SET_APN,"test.apn"); action(&c,CELL_CONNECT,NULL);
    assert(c.state.phase==CELL_ONLINE);
    setenv("CELL_TEST_SLOW_OFF","1",1);
    assert(p.request(p.context,CELL_REFRESH,NULL));
    assert(cellular_linux_close(&c) && !c.running && !c.owned);
    unsetenv("CELL_TEST_SLOW_OFF");
    FILE *f=fopen(log,"r"); assert(f); char all[4096]; size_t n=fread(all,1,sizeof(all)-1,f); all[n]=0; fclose(f);
    assert(!strstr(all,"1234") && !strstr(all,"test.apn")); unlink(log);
    puts("CELLULAR: network exclusion, SIM/PIN, APN, cancellation, link loss, roaming, cleanup faults passed");
    return 0;
}
