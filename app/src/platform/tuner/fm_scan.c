#define _GNU_SOURCE
#include "src/platform/tuner/fm_scan.h"
#include "src/platform/linux/board_port.h"
#include "src/platform/tuner/t4b_uart.h"
#include "src/platform/tuner/t4b_trace.h"
#include "src/core/player/fm_request.h"
#include "src/services/radio/fm_rds.h"
#include <stdio.h>
#include <string.h>
#include <time.h>
/* Each worker owns its recorder, including concurrent rejected acquisitions. */
static _Thread_local t4b_trace_t *scan_trace;
#define TRACE(kind,a,b,c) t4b_trace_record(scan_trace,kind,a,b,c,NULL,0)

static uint32_t clock_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC,&t);
    return (uint32_t)((uint64_t)t.tv_sec*1000+t.tv_nsec/1000000);
}
static void pause_tick(void)
{ const struct timespec t={0,10000000}; nanosleep(&t,NULL); }
static bool wait_ms(fm_scan_t *scan,unsigned ms)
{
    uint32_t start=clock_ms();
    TRACE("WAIT_BEGIN",ms,start,0);
    while(clock_ms()-start<ms) {
        if(atomic_load(&scan->cancel)) { TRACE("WAIT_CANCEL",ms,clock_ms()-start,0); return false; }
        pause_tick();
    }
    TRACE("WAIT_END",ms,clock_ms()-start,0);
    return true;
}
static bool gpio(board_control_t pin,unsigned value)
{
    TRACE("GPIO_REQUEST",pin,value,0);
    if(!board_request(pin,value)) { TRACE("GPIO_REQUEST_FAILED",pin,value,errno); return false; }
    uint32_t start=clock_ms();
    do {
        unsigned actual=0;
        bool read=board_read(pin,&actual);
        TRACE("GPIO_READBACK",pin,read? (long)actual:-1,clock_ms()-start);
        if(read && actual==value) return true;
        pause_tick();
    } while(clock_ms()-start<500);
    TRACE("GPIO_TIMEOUT",pin,value,clock_ms()-start);
    return false;
}
static bool command(fm_scan_t *scan,t4b_uart_t *uart,uint8_t type,uint8_t message,
                    const uint8_t *data,size_t length,uint8_t reply_type,
                    uint8_t reply_message,size_t min,size_t max)
{
    t4b_frame_t request={.type=type,.message=message,.length=length};
    /* Cleanup Stop is bounded by the UART deadline, not by UI cancellation.
     * Camera/Browser may request cancellation on every UI tick. */
    bool cleanup_stop=type==1 && message==2;
    if(!cleanup_stop && atomic_load(&scan->cancel)) return false;
    if(length) memcpy(request.payload,data,length);
    if(!t4b_uart_begin(uart,&request,reply_type,reply_message,min,max,clock_ms(),4000)) return false;
    /* An in-flight request must reach its bounded response/deadline before
     * Stop. Cancelling transmitted bytes poisons the real UART transport:
     * flushing cannot prevent the tuner from executing the command later.
     * I/O errors can leave status WAITING, so also test the transport flag. */
    while(uart->transaction.status==T4B_WAITING && !uart->failed) {
        t4b_uart_poll(uart,clock_ms());
        pause_tick();
    }
    /* Status transitions below replace repetitive successful poll logs. */
    if(scan->mode && (message!=0x10 || uart->transaction.status!=T4B_DONE)) fprintf(stderr,"DAB_TRANSACTION mono_ms=%u serial=%u type=%u command=%02x status=%u length=%zu nak=%02x transport_failed=%u cancel=%u\n",
        clock_ms(),uart->transaction.serial,type,message,uart->transaction.status,uart->transaction.reply.length,
        uart->transaction.status==T4B_NAK && uart->transaction.reply.length?uart->transaction.reply.payload[0]:0,
        uart->failed,atomic_load(&scan->cancel));
    if(!scan->mode && type==1 && (message==0x68 || message==0x2d) &&
       !atomic_load(&scan->cancel) && (uart->failed || uart->transaction.status!=T4B_DONE))
        fprintf(stderr,"FM_SCAN_RDS khz=%u command=%02x status=%u transport_failed=%u\n",
                scan->cursor,message,uart->transaction.status,uart->failed);
    return (cleanup_stop || !atomic_load(&scan->cancel)) && !uart->failed && uart->transaction.status==T4B_DONE;
}
static bool ack(fm_scan_t *s,t4b_uart_t *u,uint8_t type,uint8_t message,
                const uint8_t *data,size_t length)
{ return command(s,u,type,message,data,length,0,1,0,0); }
static bool query(fm_scan_t *s,t4b_uart_t *u,uint8_t message,size_t min,size_t max)
{ return command(s,u,1,message,NULL,0,1,message,min,max); }
static unsigned value(t4b_uart_t *u)
{
    unsigned result=0;
    for(size_t i=0;i<u->transaction.reply.length;++i)
        result=(result<<8)|u->transaction.reply.payload[i];
    return result;
}
static bool settled(fm_scan_t *s,t4b_uart_t *u,unsigned timeout)
{
    uint32_t start=clock_ms();
    do {
        if(!query(s,u,0x10,1,3)) return false;
        if(u->transaction.reply.payload[0]==0) return true;
        if(u->transaction.reply.payload[0]>2 || !wait_ms(s,200)) return false;
    } while(clock_ms()-start<timeout);
    return false;
}
static void observe_name(fm_scan_t *s,t4b_uart_t *u,unsigned khz,unsigned index)
{
    /* Best effort: a missing or changing RDS PS leaves the frequency visible.
     * Every value is bracketed by the same tune and PI before publication. */
    uint8_t first[96];
    size_t length=0;
    unsigned before=0,after=0,pi_before=0,pi_after=0;
    if(!wait_ms(s,500) || !query(s,u,0x12,4,4)) return;
    before=value(u);
    if(!query(s,u,0x68,2,2)) return;
    pi_before=value(u);
    if(!command(s,u,1,0x2d,fm_program_name_request,sizeof(fm_program_name_request),1,0x2d,2,sizeof(first))) return;
    length=u->transaction.reply.length;
    memcpy(first,u->transaction.reply.payload,length);
    if(!command(s,u,1,0x2d,fm_program_name_request,sizeof(fm_program_name_request),1,0x2d,2,sizeof(first))) return;
    if(u->transaction.reply.length!=length || memcmp(first,u->transaction.reply.payload,length)) {
        fprintf(stderr,"FM_SCAN_RDS khz=%u reason=changing_ps\n",khz);
        return;
    }
    if(!query(s,u,0x68,2,2)) return;
    pi_after=value(u);
    if(!query(s,u,0x12,4,4)) return;
    after=value(u);
    fm_rds_t rds={0};
    if(fm_rds_observe(&rds,khz,before,after,(uint16_t)pi_before,(uint16_t)pi_after,
                      first,length,NULL,0) && rds.name[0] &&
       strlen(rds.name)<sizeof(s->names[index])) {
        memcpy(s->names[index],rds.name,strlen(rds.name)+1);
        s->pi[index]=rds.pi;
        fprintf(stderr,"FM_SCAN_NAME khz=%u pi=%04x name=%s\n",khz,rds.pi,rds.name);
    } else fprintf(stderr,"FM_SCAN_RDS khz=%u reason=rejected before=%u after=%u pi_before=%04x pi_after=%04x ps_bytes=%zu\n",
                   khz,before,after,pi_before,pi_after,length);
}
static bool dab_stable(fm_scan_t *s,t4b_uart_t *u,unsigned *total)
{
    uint32_t began=clock_ms(); unsigned previous=255;
    for(;;) {
        if(!query(s,u,0x10,1,3)) return false;
        unsigned status=u->transaction.reply.payload[0];
        if(status!=previous) { fprintf(stderr,"DAB_DB_STATE status=%u\n",status); previous=status; }
        if(status==0 || status==3) break;
        /* Sorting/reconfiguration is not an empty DB. Let a bounded transient
         * settle, then still require two identical complete enumerations. */
        if((status!=4 && status!=5) || clock_ms()-began>=5000 || !wait_ms(s,100)) return false;
    }
    if(!query(s,u,0x13,4,4)) return false;
    *total=value(u);
    TRACE("DB_TOTAL",*total,u->transaction.serial,0);
    return *total<=DAB_SERVICES_MAX;
}
static bool ready(fm_scan_t *s,t4b_uart_t *u)
{
    uint32_t began=clock_ms();
    do {
        if(ack(s,u,0,0,NULL,0)) return true;
        /* Only retry the read-only Ready query after an explicit NAK.
         * Timeout/transport failure is uncertain; never resend Reset/Search. */
        if(!s->mode || u->failed || u->transaction.status!=T4B_NAK ||
           !wait_ms(s,100)) return false;
    } while(clock_ms()-began<4000);
    return false;
}
static bool dab_enumerate(fm_scan_t *s,t4b_uart_t *u)
{
    if(s->mode==2) {
        const uint8_t range[]={0,40};
        fprintf(stderr,"DAB_RF_BEGIN adapter=t4b range=0..40 profile=none db_rebuild=explicit fic=unavailable codec=unavailable audio_frames=unavailable\n");
        if(!ack(s,u,1,4,range,2)) return false;
        uint32_t began=clock_ms();
        bool searching=false,finished=false; unsigned previous=255;
        unsigned counter_last=0,counter_peak=0,counter_samples=0;
        while(clock_ms()-began<180000) {
            if(!query(s,u,0x10,1,3)) return false;
            unsigned status=u->transaction.reply.payload[0];
            TRACE("SEARCH_STATE",status,clock_ms()-began,u->transaction.serial);
            if(status!=previous) {
                fprintf(stderr,"DAB_RF_STATE status=%u elapsed_ms=%u\n",status,clock_ms()-began);
                previous=status;
            }
            if(status==1) {
                searching=true;
                /* Read-only progress, never a final total or a catalog. An
                 * explicit NAK is unavailable, not zero. Timeout still poisons
                 * the transport and cannot be disguised as completed RF. */
                if(query(s,u,0x14,1,1)) {
                    counter_last=value(u); ++counter_samples;
                    if(counter_last>counter_peak) counter_peak=counter_last;
                    TRACE("SEARCH_COUNTER",counter_last,counter_peak,counter_samples);
                    fprintf(stderr,"DAB_RF_COUNTER mono_ms=%u elapsed_ms=%u serial=%u value=%u peak=%u samples=%u final=0\n",
                        clock_ms(),clock_ms()-began,u->transaction.serial,counter_last,counter_peak,counter_samples);
                } else {
                    TRACE("SEARCH_COUNTER_UNAVAILABLE",u->transaction.status,u->failed,atomic_load(&s->cancel));
                    fprintf(stderr,"DAB_RF_COUNTER_UNAVAILABLE status=%u transport_failed=%u cancel=%u\n",
                        u->transaction.status,u->failed,atomic_load(&s->cancel));
                    if(u->failed || u->transaction.status!=T4B_NAK || atomic_load(&s->cancel)) return false;
                }
            }
            else if(searching && (status==0 || status==3)) { finished=true; break; }
            if(status>5 || !wait_ms(s,250)) return false;
        }
        fprintf(stderr,"DAB_RF_COMPLETE searching_seen=%u terminal_seen=%u elapsed_ms=%u\n",searching,finished,clock_ms()-began);
        TRACE("SEARCH_COUNTER_SUMMARY",counter_last,counter_peak,counter_samples);
        fprintf(stderr,"DAB_RF_COUNTER_SUMMARY last=%u peak=%u samples=%u available=%u final=0\n",
            counter_last,counter_peak,counter_samples,counter_samples!=0);
        if(!finished) return false;
    }
    unsigned total=0;
    if(!dab_stable(s,u,&total)) return false;
    fprintf(stderr,"DAB_DB_TOTAL count=%u metadata_verified=0 audio_verified=0\n",total);
    for(unsigned pass=0;pass<2;++pass) {
        for(unsigned i=0;i<total;++i) {
            uint8_t index[]={0,0,0,(uint8_t)i,0};
            if(!command(s,u,1,0x49,index,4,1,0x49,DAB_INFO_SIZE,DAB_INFO_SIZE) ||
               !dab_info_valid(u->transaction.reply.payload,u->transaction.reply.length)) return false;
            if(!pass) memcpy(s->dab_info[i],u->transaction.reply.payload,DAB_INFO_SIZE);
            else if(!dab_info_equal(s->dab_info[i],u->transaction.reply.payload)) return false;
            char name[96]={0},ensemble[64]={0};
            if(!command(s,u,1,0x2d,index,5,1,0x2d,2,96) ||
               !t4b_text_decode(name,sizeof(name),u->transaction.reply.payload,u->transaction.reply.length) ||
               !name[0]) return false;
            if(!command(s,u,1,0x41,index,5,1,0x41,2,96) ||
               !t4b_text_decode(ensemble,sizeof(ensemble),u->transaction.reply.payload,u->transaction.reply.length) ||
               !ensemble[0]) return false;
            if(!pass) {
                memcpy(s->names[i],name,sizeof(name));
                memcpy(s->ensembles[i],ensemble,sizeof(ensemble));
                for(unsigned j=0;j<i;++j) if(dab_info_equal(s->dab_info[j],s->dab_info[i])) return false;
            } else if(strcmp(s->names[i],name) || strcmp(s->ensembles[i],ensemble)) return false;
            fprintf(stderr,"DAB_ENUM pass=%u index=%u scids=%u sid=%02x%02x%02x%02x eid=%02x%02x\n",
                pass+1,i,s->dab_info[i][1],s->dab_info[i][2],s->dab_info[i][3],
                s->dab_info[i][4],s->dab_info[i][5],s->dab_info[i][6],s->dab_info[i][7]);
        }
        unsigned after=0;
        if(!dab_stable(s,u,&after) || after!=total || !wait_ms(s,100)) return false;
    }
    atomic_store(&s->count,total);
    s->complete=true;
    fprintf(stderr,"DAB_ENUM_COMPLETE count=%u rf_scan=%u\n",total,s->mode==2);
    return true;
}
static void *run(void *context)
{
    fm_scan_t *s=context;
    scan_trace=t4b_trace_create();
    if(scan_trace) fprintf(stderr,"TUNER_SCAN_SESSION pid=%ld session=%llu mode=%u generation=%llu token=%llu\n",
        (long)getpid(),(unsigned long long)scan_trace->session_ns,s->mode,
        (unsigned long long)s->trace_generation,(unsigned long long)s->trace_token);
    TRACE("WORKER_BEGIN",s->mode,clock_ms(),0);
    t4b_uart_t uart={.fd=-1};
    bool okay=false;
    bool cancelled=false;
    bool stop_confirmed=true;
    bool tuner_owned=false;
    unsigned level;
    const board_control_t pins[]={BOARD_AMP_POWER,BOARD_AMP_UNMUTE,BOARD_AMP_FAULT};
    for(unsigned i=0;i<3;++i) {
        bool read=board_read(pins[i],&level);
        TRACE("PREFLIGHT_GPIO",pins[i],read?(long)level:-1,i==2);
        if(!read || level!=(unsigned)(i==2)) goto cleanup;
    }
    TRACE("TUNER_ACQUIRE_BEGIN",0,0,0);
    bool opened=t4b_uart_open(&uart,"/dev/ttymxc4");
    TRACE("TUNER_ACQUIRE_END",opened,uart.fd,opened?0:errno);
    if(!opened) goto cleanup;
    uart.transaction.observer=t4b_trace_record;
    uart.transaction.observer_context=scan_trace;
    TRACE("UART_CONFIGURED",115200,8,0);
    tuner_owned=true;
    if(!gpio(BOARD_TUNER_ENABLE,0) || !gpio(BOARD_TUNER_POWER,0) ||
       !gpio(BOARD_TUNER_RESET,0) || !wait_ms(s,100) ||
       !gpio(BOARD_TUNER_RESET,1) || !wait_ms(s,100) ||
       !gpio(BOARD_TUNER_POWER,1) || !wait_ms(s,5000)) goto cleanup;
    const uint8_t reset=0,volume=2,forward=1;
    if(!ack(s,&uart,0,1,&reset,1) || !wait_ms(s,1000) ||
       !ready(s,&uart) ||
       !command(s,&uart,0,2,NULL,0,0,2,4,4) || value(&uart)!=0x0000080a ||
       !ack(s,&uart,1,0x22,&volume,1)) goto cleanup;
    if(s->mode) { okay=dab_enumerate(s,&uart); goto cleanup; }
    unsigned last=s->cursor?s->cursor:FM_MIN_KHZ;
    const uint8_t tune[]={1,(uint8_t)(last>>24),(uint8_t)(last>>16),
                          (uint8_t)(last>>8),(uint8_t)last};
    if(!ack(s,&uart,1,0,tune,sizeof(tune)) || !settled(s,&uart,12000)) goto cleanup;
    for(;;) {
        if(!ack(s,&uart,1,3,&forward,1) || !settled(s,&uart,45000) ||
           !query(s,&uart,0x11,1,1) || value(&uart)!=1 ||
           !query(s,&uart,0x12,4,4)) goto cleanup;
        unsigned khz=value(&uart);
        if(!fm_frequency_valid(khz)) goto cleanup;
        if(khz<=last) { okay=true; s->complete=true; break; }
        last=khz; s->cursor=khz;
        unsigned n=atomic_load(&s->count);
        if(n>=FM_SCAN_CAPACITY) { okay=true; s->complete=true; break; }
        s->frequencies[n]=khz;
        s->names[n][0]=0;
        s->pi[n]=0;
        observe_name(s,&uart,khz,n);
        atomic_store(&s->count,n+1);
        fprintf(stderr,"FM_SCAN_CANDIDATE khz=%u number=%u quality=unverified\n",khz,n+1);
        if(khz==FM_MAX_KHZ) { okay=true; s->complete=true; break; }
    }
cleanup:
    if(scan_trace) scan_trace->cleanup=true;
    TRACE("CLEANUP_BEGIN",tuner_owned,uart.failed,atomic_load(&s->cancel));
    cancelled=atomic_load(&s->cancel);
    if(uart.fd>=0 && !uart.failed) {
        t4b_uart_cancel(&uart);
        stop_confirmed=ack(s,&uart,1,2,NULL,0);
    }
    /* Cancellation does not turn an in-flight timeout/I/O failure into a
     * confirmed Stop. Keep functional failure separate from GPIO release:
     * a poisoned transport cannot send Stop, but still needs full cleanup. */
    if(tuner_owned && uart.failed) stop_confirmed=false;
    if(!stop_confirmed) fprintf(stderr,"FM_SCAN_STOP_UNCONFIRMED\n");
    /* A rejected session never acquired the tuner and must not shut down
     * the GPIOs belonging to an existing owner. After acquisition, always
     * attempt full cleanup, including partial startup and transport error. */
    bool safe=true;
    if(tuner_owned) {
        safe=gpio(BOARD_TUNER_POWER,0);
        safe=gpio(BOARD_TUNER_ENABLE,0) && safe;
        safe=gpio(BOARD_TUNER_RESET,1) && safe;
    }
    t4b_uart_close(&uart);
    atomic_store(&s->released,safe && uart.fd<0);
    TRACE("TUNER_RELEASE",tuner_owned,safe,uart.fd);
    if(!safe || !stop_confirmed || (!okay && !cancelled)) s->failed=true;
    fprintf(stderr,"FM_SCAN_CLEANUP safe=%u complete=%u cancelled=%u failed=%u count=%u\n",
            safe,s->complete,cancelled,s->failed,atomic_load(&s->count));
    TRACE("WORKER_RESULT",s->complete,s->failed,atomic_load(&s->count));
    t4b_trace_finish(scan_trace); scan_trace=NULL;
    atomic_store(&s->done,true);
    return NULL;
}
void fm_scan_init(fm_scan_t *s)
{
    memset(s,0,sizeof(*s));
    atomic_init(&s->cancel,false); atomic_init(&s->done,false); atomic_init(&s->count,0);
    atomic_init(&s->complete,false); atomic_init(&s->failed,false);
    atomic_init(&s->released,false);
}
bool fm_scan_start(fm_scan_t *s)
{
    if(s->running || s->complete || s->failed) return false;
    atomic_store(&s->cancel,false); atomic_store(&s->done,false);
    atomic_store(&s->released,false);
    if(pthread_create(&s->thread,NULL,run,s)) {
        /* No worker ran, hence no tuner/GPIO ownership was acquired. */
        atomic_store(&s->released,true);
        s->failed=true;
        return false;
    }
    s->running=true; return true;
}
void fm_scan_cancel(fm_scan_t *s)
{ if(s->running) atomic_store(&s->cancel,true); }
void fm_scan_poll(fm_scan_t *s)
{
    if(s->running && atomic_load(&s->done)) {
        if(!pthread_tryjoin_np(s->thread,NULL)) s->running=false;
    }
}
void fm_scan_reset(fm_scan_t *s)
{
    if(s->running) return;
    s->cursor=0; s->complete=s->failed=false;
    atomic_store(&s->count,0);
    atomic_store(&s->done,false);
}
