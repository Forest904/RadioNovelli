#ifndef RADIO_T4B_TRACE_H
#define RADIO_T4B_TRACE_H
/* Single-owner, bounded RAM flight recorder. No file/console I/O in record().
 * RX times are userspace read completion, never electrical arrival times. */
#include <errno.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <stdatomic.h>

enum { T4B_TRACE_CAPACITY=32768, T4B_TRACE_CHUNK=64, T4B_TRACE_CLEANUP_RESERVE=256 };
typedef struct {
    uint64_t ns;
    const char *kind;
    long a,b,c;
    size_t length;
    unsigned char data[T4B_TRACE_CHUNK];
} t4b_trace_event_t;
typedef struct {
    size_t count,dropped;
    bool cleanup;
    uint64_t session_ns;
    bool player;
    unsigned slot;
    t4b_trace_event_t events[T4B_TRACE_CAPACITY];
} t4b_trace_t;
static inline void t4b_trace_record(void *context,const char *kind,long a,long b,long c,
                                     const void *data,size_t length)
{
    t4b_trace_t *trace=context;
    if(!trace) return;
    int saved=errno;
    do {
        if(trace->count==(trace->cleanup?T4B_TRACE_CAPACITY:T4B_TRACE_CAPACITY-T4B_TRACE_CLEANUP_RESERVE)) {
            ++trace->dropped; break;
        }
        struct timespec ts; clock_gettime(CLOCK_MONOTONIC,&ts);
        size_t n=length>T4B_TRACE_CHUNK?T4B_TRACE_CHUNK:length;
        t4b_trace_event_t *e=&trace->events[trace->count++];
        *e=(t4b_trace_event_t){.ns=(uint64_t)ts.tv_sec*1000000000+ts.tv_nsec,
            .kind=kind,.a=a,.b=b,.c=c,.length=n};
        if(n) memcpy(e->data,data,n);
        if(!length) break;
        data=(const unsigned char *)data+n; length-=n;
    } while(length);
    errno=saved;
}
static inline t4b_trace_t *t4b_trace_create(void)
{
    t4b_trace_t *t=calloc(1,sizeof(*t));
    if(t) {
        static atomic_uint next_slot;
        t->slot=atomic_fetch_add(&next_slot,1)%8;
        struct timespec ts; clock_gettime(CLOCK_MONOTONIC,&ts);
        t->session_ns=(uint64_t)ts.tv_sec*1000000000+ts.tv_nsec;
    }
    if(!t) fprintf(stderr,"DAB_TRACE_UNAVAILABLE reason=allocation\n");
    return t;
}
/* Only after tuner release. Atomic last-session replacement in volatile /run;
 * an explicit directory override is useful for offline tests. No eMMC sync.
 * Allocation/output failure never changes the scan's functional outcome. */
static inline void t4b_trace_finish(t4b_trace_t *t)
{
    if(!t) return;
    int saved=errno;
    const char *dir=getenv("RADIO_DAB_TRACE_DIR");
    if(!dir) dir="/run";
    char temporary[512],final[512];
    int fd=-1; FILE *f=NULL; bool okay=false;
    int n=snprintf(temporary,sizeof(temporary),"%s/radio4g-dab-trace-XXXXXX",dir);
    /* Separate rotating histories prevent the outgoing player or a rejected
     * request from overwriting the scanner's evidence. Eight slots per kind. */
    int m=t->player?snprintf(final,sizeof(final),"%s/radio4g-player-trace-%llu.log",dir,
        (unsigned long long)t->slot):
        snprintf(final,sizeof(final),"%s/radio4g-dab-trace.log",dir);
    if(n<0 || m<0 || (size_t)n>=sizeof(temporary) || (size_t)m>=sizeof(final)) goto done;
    fd=mkstemp(temporary);
    if(fd<0) goto done;
    f=fdopen(fd,"w");
    if(!f) { close(fd); unlink(temporary); goto done; }
    fprintf(f,"DAB_TRACE_V2 pid=%ld session=%llu owner=%s count=%zu dropped=%zu clock=CLOCK_MONOTONIC rx=read_completion\n",
            (long)getpid(),(unsigned long long)t->session_ns,t->player?"player":"scan",t->count,t->dropped);
    for(size_t i=0;i<t->count;++i) {
        const t4b_trace_event_t *e=&t->events[i];
        fprintf(f,"ns=%llu kind=%s a=%ld b=%ld c=%ld length=%zu data=",
                (unsigned long long)e->ns,e->kind,e->a,e->b,e->c,e->length);
        for(size_t j=0;j<e->length;++j) fprintf(f,"%02x",e->data[j]);
        fputc('\n',f);
    }
    okay=!ferror(f);
    if(fclose(f)) okay=false;
    if(okay && rename(temporary,final)) okay=false;
    if(okay && !t->player) {
        char history[512];
        int h=snprintf(history,sizeof(history),"%s/radio4g-scan-trace-%u.log",dir,t->slot);
        if(h>0 && (size_t)h<sizeof(history)) {
            /* Latest remains compatible; bounded hard-link history costs no
             * duplicate data and preserves the preceding scan at handoff. */
            unlink(history);
            if(link(final,history)) fprintf(stderr,"TUNER_TRACE_HISTORY_FAILED session=%llu errno=%d\n",
                (unsigned long long)t->session_ns,errno);
        }
    }
    if(!okay) unlink(temporary);
done:
    fprintf(stderr,"DAB_TRACE_RESULT session=%llu owner=%s saved=%u events=%zu dropped=%zu%s%s\n",
            (unsigned long long)t->session_ns,t->player?"player":"scan",okay,t->count,t->dropped,okay?" path=":"",okay?final:"");
    free(t); errno=saved;
}
#endif
