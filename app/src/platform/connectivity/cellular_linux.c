#define _GNU_SOURCE
#include "src/platform/connectivity/cellular_linux.h"
#include "src/platform/workers/thread_reap.h"
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
extern char **environ;
#ifndef RADIO_CELLULAR_HELPER
#define RADIO_CELLULAR_HELPER "/usr/bin/radio4g-cellular"
#endif
static unsigned long long now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return (unsigned long long)t.tv_sec*1000+t.tv_nsec/1000000; }
static void wipe(void *p,size_t n) { volatile unsigned char *s=p; while(n--) *s++=0; }
static const char *message(cellular_phase_t p)
{
    static const char *const messages[]={"Wi-Fi selezionato; cellulare spento", "Dati mobili spenti",
        "Avvio modem; attendere", "SIM: inserire il PIN (un solo tentativo)", "SIM assente o non pronta",
        "SIM bloccata: verificare PIN/PUK fuori dalla radio", "Ricerca rete LTE", "Roaming bloccato",
        "Modem registrato. Imposta APN e premi Connetti.", "Connessione dati in corso", "Dati mobili connessi tramite LTE", "Chiusura rete e modem in corso",
        "Operazione non riuscita; modem spento", "Chiusura non confermata: controllare diagnostica",
        "PIN richiesto. Tentativo già usato. Arresta e riavvia la radio."};
    return (unsigned)p<sizeof(messages)/sizeof(*messages)?messages[p]:"Errore cellulare";
}
static void phase(cellular_linux_t *c,cellular_phase_t p)
{ c->result.phase=p; atomic_store(&c->progress,p); fprintf(stderr,"CELLULAR_PHASE state=%u\n",(unsigned)p); }
/* Secrets travel through an anonymous pipe, never argv/env/log files.
 * Cancellation waits for the bounded operation (power pulses must finish).
 * A watchdog kills the whole operation group before cleanup can run. */
static int run(const char *op,const char *secret,unsigned seconds)
{
    int input[2]; if(pipe2(input,O_CLOEXEC)) return 125;
    posix_spawn_file_actions_t a; posix_spawn_file_actions_init(&a);
    posix_spawn_file_actions_adddup2(&a,input[0],STDIN_FILENO);
    posix_spawn_file_actions_addclose(&a,input[1]);
    posix_spawn_file_actions_addopen(&a,STDOUT_FILENO,"/dev/null",O_WRONLY,0);
    posix_spawn_file_actions_addopen(&a,STDERR_FILENO,"/dev/null",O_WRONLY,0);
    posix_spawnattr_t attr; posix_spawnattr_init(&attr);
    posix_spawnattr_setflags(&attr,POSIX_SPAWN_SETPGROUP); posix_spawnattr_setpgroup(&attr,0);
    char *args[]={RADIO_CELLULAR_HELPER,(char *)op,NULL}; pid_t pid;
    int error=posix_spawn(&pid,args[0],&a,&attr,args,environ);
    posix_spawn_file_actions_destroy(&a); posix_spawnattr_destroy(&attr); close(input[0]);
    bool sent=true;
    if(!error && secret) {
        char payload[103]; int n=snprintf(payload,sizeof(payload),"%s\n",secret);
        ssize_t bytes; do { bytes=write(input[1],payload,(size_t)n); } while(bytes<0 && errno==EINTR);
        sent=bytes==n; wipe(payload,sizeof(payload));
    }
    close(input[1]);
    if(error) { fprintf(stderr,"CELLULAR_OPERATION action=%s spawn_error=%d\n",op,error); return 127; }
    unsigned long long started=now_ms(),deadline=started+seconds*1000u;
    for(;;) {
        int status; pid_t done=waitpid(pid,&status,WNOHANG);
        if(done==pid) {
            int rc=sent && WIFEXITED(status)?WEXITSTATUS(status):125;
            if(rc || strcmp(op,"status")) fprintf(stderr,"CELLULAR_OPERATION mono_ms=%llu pid=%ld action=%s result=%d signal=%d elapsed_ms=%llu\n",
                now_ms(),(long)pid,op,rc,WIFSIGNALED(status)?WTERMSIG(status):0,now_ms()-started);
            return rc;
        }
        if(done<0 && errno!=EINTR) return 125;
        if(now_ms()>=deadline) {
            fprintf(stderr,"CELLULAR_OPERATION mono_ms=%llu action=%s timeout_s=%u pid=%ld\n",now_ms(),op,seconds,(long)pid);
            kill(-pid,SIGKILL);
            /* A stuck kernel call must not make the UI report successful cleanup. */
            for(unsigned i=0;i<100;++i) {
                if(waitpid(pid,&status,WNOHANG)==pid) return 124;
                const struct timespec pause={0,10000000}; nanosleep(&pause,NULL);
            }
            return 126;
        }
        const struct timespec pause={0,20000000}; nanosleep(&pause,NULL);
    }
}
static bool cleanup(cellular_linux_t *c)
{
    phase(c,CELL_STOPPING);
    if(c->owned && run("off",NULL,120)) { c->fault=true; phase(c,CELL_FAULT); return false; }
    c->owned=false; c->result.operator_name[0]=0;
    if(c->fault) phase(c,CELL_FAULT);
    return !c->fault;
}
static void *worker(void *context)
{
    cellular_linux_t *c=context;
    sigset_t blocked; sigemptyset(&blocked); sigaddset(&blocked,SIGPIPE);
    pthread_sigmask(SIG_BLOCK,&blocked,NULL);
    bool failed=false;
    if(c->action==CELL_REFRESH) {
        if(run("status",NULL,35)) { failed=true; goto cancelled; }
        phase(c,CELL_ONLINE); goto done;
    }
    if(c->action==CELL_USE_WIFI || c->action==CELL_DISABLE || c->action==CELL_CANCEL) {
        if(cleanup(c)) {
            c->result.wifi_selected=c->result.wifi_selected || c->action==CELL_USE_WIFI;
            phase(c,c->result.wifi_selected?CELL_WIFI:CELL_OFF);
        }
        goto done;
    }
    if(c->action==CELL_ENABLE) {
        if(!linux_wifi_close(c->wifi)) { c->fault=true; phase(c,CELL_FAULT); goto done; }
        c->wifi_reset=true; c->result.wifi_selected=false;
        if(atomic_load(&c->cancel)) goto cancelled;
        c->owned=true; phase(c,CELL_STARTING);
        int rc=run("on",NULL,110);
        if(rc==20) { c->owned=false; c->fault=true; phase(c,CELL_FAULT); goto done; }
        if(rc) { failed=true; goto cancelled; }
    }
    if(c->action==CELL_SUBMIT_PIN) {
        c->pin_attempted=true;
        int rc=run("pin",c->pin,40); wipe(c->pin,sizeof(c->pin));
        if(rc) { phase(c,rc==15?CELL_PIN_LIMIT:CELL_SIM_BLOCKED); goto done; }
    }
    if(c->action==CELL_CONNECT) {
        if(run("apn",c->apn,5)) { failed=true; goto cancelled; }
    }
    phase(c,CELL_SEARCHING);
    unsigned long long deadline=now_ms()+180000;
    int rc;
    do {
        if(atomic_load(&c->cancel)) goto cancelled;
        rc=run("probe",NULL,35);
        if(rc==10 || rc==15) { phase(c,rc==15 || c->pin_attempted?CELL_PIN_LIMIT:CELL_PIN); goto done; }
        if(rc==11 || rc==12 || rc==13) {
            phase(c,rc==11?CELL_SIM_MISSING:rc==12?CELL_SIM_BLOCKED:CELL_ROAMING); goto done;
        }
        if(rc!=14) break;
        const struct timespec pause={1,0}; nanosleep(&pause,NULL);
    } while(now_ms()<deadline);
    if(rc) { failed=true; goto cancelled; }
    if(c->action!=CELL_CONNECT) {
        phase(c,CELL_REGISTERED);
        snprintf(c->result.message,sizeof(c->result.message),"Modem registrato. Imposta APN e premi Connetti.");
        goto done;
    }
    if(atomic_load(&c->cancel)) goto cancelled;
    phase(c,CELL_CONNECTING);
    /* Packet attachment can add two queries and a bounded 20 s attach. */
    if(run("connect",NULL,150)) { failed=true; goto cancelled; }
    phase(c,CELL_ONLINE);
    goto done;
cancelled:
    if(cleanup(c)) phase(c,failed?CELL_ERROR:CELL_OFF);
done:
    if(atomic_load(&c->cancel) && c->owned) { if(cleanup(c)) phase(c,CELL_OFF); }
    wipe(c->pin,sizeof(c->pin));
    if(!c->result.message[0]) snprintf(c->result.message,sizeof(c->result.message),"%s",message(c->result.phase));
    c->result.busy=false;
    atomic_store(&c->done,true); return NULL;
}
static bool rejected(cellular_linux_t *c,cellular_action_t a,const char *reason)
{
    fprintf(stderr,"CELLULAR_REJECT mono_ms=%llu action=%u phase=%u busy=%u reason=%s\n",
        now_ms(),(unsigned)a,(unsigned)c->state.phase,c->running,reason);
    snprintf(c->state.message,sizeof(c->state.message),"Operazione non disponibile nello stato attuale; verificare modem, rete e APN.");
    return false;
}
static bool request(void *context,cellular_action_t a,const char *value)
{
    cellular_linux_t *c=context;
    if(a==CELL_CANCEL && c->running) { atomic_store(&c->cancel,true); return true; }
    if(c->running || (c->fault && a!=CELL_DISABLE && a!=CELL_USE_WIFI)) return rejected(c,a,"busy-or-fault");
    if(a==CELL_SET_APN) {
        if(c->owned && c->state.phase==CELL_ONLINE) return rejected(c,a,"online");
        if(!cellular_apn_valid(value)) return rejected(c,a,"invalid-apn");
        snprintf(c->apn,sizeof(c->apn),"%s",value); c->state.apn_set=true; return true;
    }
    if(a==CELL_ENABLE && c->owned) return rejected(c,a,"already-owned");
    if(a==CELL_CONNECT && (!c->owned || !c->state.apn_set || c->state.phase!=CELL_REGISTERED)) return rejected(c,a,"not-ready");
    if(a==CELL_REFRESH && (!c->owned || c->state.phase!=CELL_ONLINE)) return rejected(c,a,"not-online");
    if(a==CELL_SUBMIT_PIN) {
        if(!c->owned || c->state.phase!=CELL_PIN || c->pin_attempted || !cellular_pin_valid(value)) return rejected(c,a,"pin-not-allowed");
        snprintf(c->pin,sizeof(c->pin),"%s",value);
    }
    c->action=a; c->result=c->state; c->result.message[0]=0;
    atomic_store(&c->cancel,false); atomic_store(&c->done,false);
    atomic_store(&c->progress,a==CELL_REFRESH?CELL_ONLINE:a==CELL_DISABLE||a==CELL_USE_WIFI||a==CELL_CANCEL?CELL_STOPPING:CELL_STARTING);
    int error=pthread_create(&c->thread,NULL,worker,c);
    if(error) { wipe(c->pin,sizeof(c->pin)); fprintf(stderr,"CELLULAR_WORKER errno=%d\n",error); return rejected(c,a,"worker-start"); }
    c->running=true; c->state.busy=a!=CELL_REFRESH; return true;
}
static bool wifi_request(void *context,wifi_action_t a,const wifi_network_t *n,const char *p)
{
    cellular_linux_t *c=context;
    if(c->running || !c->state.wifi_selected || c->fault) {
        snprintf(c->wifi->state.message,sizeof(c->wifi->state.message),"Seleziona Wi-Fi in Dati mobili prima di connettere.");
        return false;
    }
    wifi_port_t port=linux_wifi_port(c->wifi); return port.request(port.context,a,n,p);
}
void cellular_linux_init(cellular_linux_t *c,linux_wifi_t *wifi)
{
    *c=(cellular_linux_t){.wifi=wifi}; atomic_init(&c->cancel,false); atomic_init(&c->done,false); atomic_init(&c->progress,CELL_WIFI);
    c->state.phase=CELL_WIFI; c->state.wifi_selected=true;
    snprintf(c->state.message,sizeof(c->state.message),"%s",message(CELL_WIFI));
}
cellular_port_t cellular_linux_port(cellular_linux_t *c) { return (cellular_port_t){c,request}; }
wifi_port_t cellular_wifi_port(cellular_linux_t *c) { return (wifi_port_t){c,wifi_request}; }
bool cellular_linux_poll(cellular_linux_t *c)
{
    if(!c->running) {
        if(c->state.phase==CELL_ONLINE && now_ms()>=c->next_status) {
            (void)request(c,CELL_REFRESH,NULL); return true;
        }
        return c->state.wifi_selected?linux_wifi_poll(c->wifi):false;
    }
    if(atomic_load(&c->done)) {
        if(pthread_tryjoin_np(c->thread,NULL)) return false;
        c->running=false; c->state=c->result;
        c->next_status=now_ms()+5000;
        if(c->wifi_reset) { linux_wifi_init(c->wifi); c->wifi_reset=false; }
        if(c->owned) {
            FILE *f=fopen("/run/cellular/operator","r");
            if(f) { if(!fgets(c->state.operator_name,sizeof(c->state.operator_name),f)) c->state.operator_name[0]=0; fclose(f); }
        }
        return true;
    }
    cellular_phase_t p=(cellular_phase_t)atomic_load(&c->progress);
    if(c->state.phase==p) return false;
    c->state.busy=true; c->state.phase=p; snprintf(c->state.message,sizeof(c->state.message),"%s",message(p)); return true;
}
bool cellular_linux_close(cellular_linux_t *c)
{
    atomic_store(&c->cancel,true);
    if(c->running) {
        if(!radio_thread_reap(c->thread,CELLULAR_SHUTDOWN_BUDGET_MS)) return false;
        c->running=false;
    }
    bool ok=cleanup(c); wipe(c->pin,sizeof(c->pin)); wipe(c->apn,sizeof(c->apn));
    bool wifi_ok=linux_wifi_close(c->wifi);
    printf("UI_CELLULAR_CLEANUP confirmed=%u\n",ok);
    return wifi_ok && ok;
}
