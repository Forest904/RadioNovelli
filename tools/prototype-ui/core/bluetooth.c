#define _GNU_SOURCE
#include "core/bluetooth.h"
#include <stdio.h>
#include <string.h>
#include <time.h>
static uint64_t now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return (uint64_t)t.tv_sec*1000+t.tv_nsec/1000000; }
static void pause_worker(void) { const struct timespec t={0,50000000}; nanosleep(&t,NULL); }
const char *bt_connection_status(const bt_state_t *s)
{
    if(!s || !s->available) return "Non disponibile";
    if(s->cleanup_failed) return "Errore di connessione";
    if(s->busy) return "Operazione in corso";
    for(unsigned i=0;i<s->count;i++) if(s->devices[i].connected && s->devices[i].sink)
        return s->devices[i].resolved && s->devices[i].pcm?"Cuffie connesse":"Connessione audio in attesa";
    return "Non connesso";
}
int bt_find(const bt_state_t *s,const char *path)
{ for(unsigned i=0;i<s->count;i++) if(!strcmp(s->devices[i].path,path)) return (int)i; return -1; }
void bt_upsert(bt_state_t *s,const bt_device_t *d)
{
    int i=bt_find(s,d->path);
    if(i<0) for(unsigned j=0;j<s->count;j++) if(d->address[0] && !strcmp(s->devices[j].address,d->address)) { i=(int)j; break; }
    if(i<0) { if(s->count==BT_MAX_DEVICES) { s->truncated=true; return; } i=(int)s->count++; }
    s->devices[i]=*d;
    if(!d->name[0]) snprintf(s->devices[i].name,sizeof(d->name),"%s",d->address[0]?d->address:"Dispositivo senza nome");
    for(char *p=s->devices[i].name;*p;p++) if((unsigned char)*p<32 || *p==127) *p=' ';
    /* snprintf may cut a valid D-Bus UTF-8 name within its final code point. */
    char *name=s->devices[i].name;
    for(size_t p=0;name[p];) {
        unsigned char c=(unsigned char)name[p];
        size_t n=c<0x80?1:(c&0xe0)==0xc0?2:(c&0xf0)==0xe0?3:(c&0xf8)==0xf0?4:1;
        if(strlen(name+p)<n) { name[p]=0; break; }
        p+=n;
    }
}
bool bt_agent_allows(const char *owner,const char *sender,const char *selected,const char *device,
                     const char *method,const char *uuid,bool pairing,bool cancelled)
{
    if(!owner || !sender || strcmp(owner,sender) || !pairing || cancelled || !device || !selected || !selected[0] || !method || strcmp(selected,device)) return false;
    /* NoInputNoOutput: only the selected, locally initiated Just Works request.
     * Numeric comparison/PIN/passkey require a different, explicit UI. */
    return !strcmp(method,"RequestAuthorization") ||
        (!strcmp(method,"AuthorizeService") && uuid && !strcmp(uuid,BT_SINK_UUID));
}
static void publish(bluetooth_t *b,bt_state_t *s)
{ pthread_mutex_lock(&b->mutex); s->revision=b->published.revision+1; b->published=*s; pthread_mutex_unlock(&b->mutex); }
static bool call(bluetooth_t *b,const char *path,const char *method,unsigned ms,bool cleanup)
{ atomic_bool never=false; return b->io.call(b->io.context,path,method,ms,cleanup?&never:&b->cancel); }
static bool read_state(bluetooth_t *b,bt_state_t *s)
{
    bt_state_t fresh={0};
    if(!b->io.read(b->io.context,&fresh,&b->cancel) || !fresh.available) {
        s->available=false; s->count=0; s->phase=BT_UNAVAILABLE;
        snprintf(s->message,sizeof(s->message),"Servizio Bluetooth non disponibile.");
        if(s->cleanup_failed) {
            s->phase=BT_ERROR; snprintf(s->message,sizeof(s->message),"Cleanup non confermato; servizio non disponibile.");
        }
        return false;
    }
    if(!s->available && !s->busy && !s->cleanup_failed) {
        s->phase=BT_IDLE; snprintf(s->message,sizeof(s->message),"Bluetooth disponibile. Seleziona Cerca dispositivi.");
    }
    memcpy(s->devices,fresh.devices,sizeof(s->devices)); s->count=fresh.count;
    s->available=true; s->discovering=fresh.discovering; s->truncated=fresh.truncated;
    if(s->cleanup_failed) {
        s->phase=BT_ERROR; snprintf(s->message,sizeof(s->message),"Cleanup non confermato. Operazioni bloccate; verificare il servizio.");
    }
    return true;
}
static void operation(bluetooth_t *b,bt_action_t a,const char *path,bt_state_t *s)
{
    bool scanning=false,ok=false,was_connected=false,mutated=false;
    s->busy=true;
    s->phase=a==BT_SCAN?BT_SEARCHING:a==BT_PAIR?BT_PAIRING:a==BT_CONNECT?BT_CONNECTING:
        a==BT_DISCONNECT?BT_DISCONNECTING:a==BT_FORGET?BT_FORGETTING:BT_IDLE;
    const char *msg=a==BT_SCAN?"Ricerca in corso...":a==BT_PAIR?"Associazione in corso...":a==BT_CONNECT?
        "Connessione in corso...":a==BT_DISCONNECT?"Disconnessione in corso...":a==BT_FORGET?"Rimozione in corso...":"Verifica Bluetooth...";
    snprintf(s->message,sizeof(s->message),"%s",msg); publish(b,s);
    if(atomic_load(&b->cancel) || !read_state(b,s)) goto finish;
    if(a==BT_REFRESH) { ok=true; goto finish; }
    int i=bt_find(s,path);
    if(a!=BT_SCAN && i<0) { s->phase=BT_ABSENT; snprintf(s->message,sizeof(s->message),"Dispositivo assente. Ripetere la ricerca."); goto finish; }
    if(i>=0) was_connected=s->devices[i].connected;
    if(a==BT_SCAN) {
        /* Settle the short ownership acquisition even when Cancel races it;
         * otherwise a late StartDiscovery could leave an untracked session. */
        scanning=true; /* Even a timeout can mean BlueZ acquired our session. */
        if(!call(b,"/org/bluez/hci0","StartDiscovery",3000,true)) goto finish;
        uint64_t end=now()+20000,refresh=0;
        while(now()<end && !atomic_load(&b->cancel)) {
            if(now()>=refresh) { if(!read_state(b,s)) break; publish(b,s); refresh=now()+500; }
            pause_worker();
        }
        ok=s->available;
    } else {
        if(a==BT_PAIR && s->devices[i].paired) {
            ok=s->devices[i].resolved && s->devices[i].sink;
            if(!ok) snprintf(s->message,sizeof(s->message),"Dispositivo gia associato. Connetti per verificare i servizi.");
            goto finish;
        }
        if(a==BT_CONNECT && !s->devices[i].paired) { snprintf(s->message,sizeof(s->message),"Associare prima il dispositivo."); goto finish; }
        if(a==BT_CONNECT && s->devices[i].resolved && !s->devices[i].sink) { snprintf(s->message,sizeof(s->message),"Dispositivo non compatibile Audio Sink."); goto finish; }
        const char *method=a==BT_PAIR?"Pair":a==BT_CONNECT?"ConnectProfile":a==BT_DISCONNECT?"Disconnect":"RemoveDevice";
        mutated=true;
        if(!call(b,path,method,a==BT_PAIR?45000:15000,false)) goto finish;
        uint64_t end=now()+10000;
        while(now()<end && !atomic_load(&b->cancel)) {
            if(!read_state(b,s)) break;
            i=bt_find(s,path);
            if(a==BT_FORGET) { if(i<0) { ok=true; break; } }
            else if(i<0) { s->phase=BT_ABSENT; break; }
            else if(a==BT_DISCONNECT) { if(!s->devices[i].connected) { ok=true; break; } }
            else if(s->devices[i].resolved) {
                if(!s->devices[i].sink) { snprintf(s->message,sizeof(s->message),"Servizi risolti: dispositivo non compatibile Audio Sink."); break; }
                if(a==BT_PAIR?s->devices[i].paired:(s->devices[i].connected && s->devices[i].pcm)) { ok=true; break; }
            }
            publish(b,s); pause_worker();
        }
    }
finish:
    if(scanning && !call(b,"/org/bluez/hci0","StopDiscovery",3000,true)) s->cleanup_failed=true;
    bool cancelled=atomic_load(&b->cancel);
    if(mutated && (a==BT_PAIR || a==BT_CONNECT) && (!ok || cancelled)) {
        if(a==BT_PAIR && !call(b,path,"CancelPairing",2000,true)) s->cleanup_failed=true;
        if(!was_connected && !call(b,path,"Disconnect",3000,true)) s->cleanup_failed=true;
    }
    /* Reconcile after cancellation too: late success must never be hidden.
     * A bond created before CancelPairing is retained, never silently removed. */
    atomic_store(&b->cancel,false);
    bool available=read_state(b,s);
    if(mutated && (a==BT_PAIR || a==BT_CONNECT) && (!ok || cancelled) && !was_connected) {
        int remaining=bt_find(s,path);
        if(!available || (remaining>=0 && s->devices[remaining].connected)) s->cleanup_failed=true;
    }
    s->busy=false;
    if(s->cleanup_failed) { s->phase=BT_ERROR; snprintf(s->message,sizeof(s->message),"Cleanup non confermato. Operazioni bloccate; verificare il servizio."); }
    else if(!available) s->phase=BT_UNAVAILABLE;
    else if(cancelled) { s->phase=BT_CANCELLED; snprintf(s->message,sizeof(s->message),"Operazione annullata. Stato riletto; eventuale bond conservato."); }
    else if(ok) { s->phase=BT_IDLE; snprintf(s->message,sizeof(s->message),s->truncated?"Elenco limitato a 48 dispositivi.":"Stato aggiornato. Solo uscita A2DP; nessun avvio audio."); }
    else if(s->phase!=BT_ABSENT) { s->phase=BT_ERROR; if(!strcmp(s->message,msg)) snprintf(s->message,sizeof(s->message),"Operazione fallita o timeout. Verificare dispositivo e servizi."); }
    publish(b,s);
}
static void *worker(void *context)
{
    bluetooth_t *b=context; bt_state_t s={0}; uint64_t refresh=0;
    while(!atomic_load(&b->stop)) {
        pthread_mutex_lock(&b->mutex);
        bool work=b->queued; bt_action_t a=b->action; char path[128]; snprintf(path,sizeof(path),"%s",b->target);
        if(work) { b->queued=false; b->active=true; }
        pthread_mutex_unlock(&b->mutex);
        if(work) {
            operation(b,a,path,&s);
            pthread_mutex_lock(&b->mutex);
            b->active=false; atomic_store(&b->cancel,false); ++b->published.revision;
            pthread_mutex_unlock(&b->mutex);
            refresh=now()+2000;
        } else if(now()>=refresh) {
            /* Background status never erases the last operation error. */
            (void)read_state(b,&s); publish(b,&s); refresh=now()+2000;
        }
        pause_worker();
    }
    b->io.close(b->io.context); return NULL;
}
static bool request(void *context,bt_action_t a,const char *path)
{
    bluetooth_t *b=context;
    if(!b->started || pthread_mutex_trylock(&b->mutex)) return false;
    if(a==BT_CANCEL) {
        bool pending=(b->active || b->queued) && b->action!=BT_FORGET && b->action!=BT_DISCONNECT;
        if(pending) atomic_store(&b->cancel,true);
        pthread_mutex_unlock(&b->mutex); return pending;
    }
    bool valid=a>=BT_REFRESH && a<BT_CANCEL &&
        ((a==BT_REFRESH || a==BT_SCAN) || (path && path[0] && strlen(path)<sizeof(b->target)));
    bool ok=valid && !b->active && !b->queued && !b->published.cleanup_failed;
    if(ok) {
        b->action=a; snprintf(b->target,sizeof(b->target),"%s",path?path:"");
        atomic_store(&b->cancel,false); b->queued=true;
        b->state.busy=true;
    }
    pthread_mutex_unlock(&b->mutex); return ok;
}
bool bluetooth_init(bluetooth_t *b,bt_io_t io)
{
    memset(b,0,sizeof(*b)); b->io=io; atomic_init(&b->cancel,false); atomic_init(&b->stop,false);
    b->state.phase=BT_UNAVAILABLE; snprintf(b->state.message,sizeof(b->state.message),"Verifica servizi Bluetooth...");
    if(pthread_mutex_init(&b->mutex,NULL)) return false;
    if(pthread_create(&b->thread,NULL,worker,b)) { pthread_mutex_destroy(&b->mutex); return false; }
    b->started=true; return true;
}
bt_port_t bluetooth_port(bluetooth_t *b) { return (bt_port_t){b,request}; }
bool bluetooth_poll(bluetooth_t *b)
{
    if(!b->started || pthread_mutex_trylock(&b->mutex)) return false;
    bool changed=b->state.revision!=b->published.revision;
    if(changed) { b->state=b->published; b->state.busy=b->state.busy || b->queued || b->active; }
    pthread_mutex_unlock(&b->mutex); return changed;
}
bool bluetooth_close(bluetooth_t *b)
{
    if(!b->started) return true;
    atomic_store(&b->stop,true); atomic_store(&b->cancel,true);
    struct timespec deadline; clock_gettime(CLOCK_REALTIME,&deadline); deadline.tv_sec+=12;
    if(pthread_timedjoin_np(b->thread,NULL,&deadline)) return false;
    b->started=false;
    bool ok=!b->published.cleanup_failed; pthread_mutex_destroy(&b->mutex); return ok;
}
