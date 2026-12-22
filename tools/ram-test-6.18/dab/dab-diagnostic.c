/*
 * Offline-built DAB diagnostic; explicit scan consent, no ClearDB opcode.
 * Shared UI transaction parser correlates serial, family, message and length.
 * It never enables the external speaker amplifier or writes board storage.
 */
#define _DEFAULT_SOURCE
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>
#include <signal.h>
#include "src/platform/tuner/t4b_uart.h"

#ifdef DAB_TEST
#define UART getenv("DAB_TEST_UART")
#else
#define UART "/dev/ttymxc4"
#endif

struct reply {
    uint8_t type, msg, serial;
    size_t len;
    uint8_t data[512];
};

static t4b_uart_t uart = {.fd = -1};
static volatile sig_atomic_t interrupted;
static int cleanup_phase;
static uint8_t range[2];
static const uint32_t band3_khz[41] = {
    174928,176640,178352,180064,181936,183648,185360,187072,188928,190640,
    192352,194064,195936,197648,199360,201072,202928,204640,206352,208064,
    209936,210096,211648,213360,215072,216928,217088,218640,220352,222064,
    223936,224096,225648,227360,229072,230784,232496,234208,235776,237488,239200
};
static void on_signal(int sig) { (void)sig; interrupted = 1; }

static int64_t now_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

static void delay_ms(unsigned int ms)
{
    struct timespec t = {ms / 1000, (long)(ms % 1000) * 1000000};
    while (nanosleep(&t, &t) && errno == EINTR) {}
}

static int uart_open(void)
{
    return t4b_uart_open(&uart, UART) ? 0 : -1;
}

static int command(uint8_t type, uint8_t msg, const uint8_t *data, size_t len,
                   struct reply *r, int timeout_ms)
{
    t4b_frame_t request = {.type=type, .message=msg, .length=len};
    uint8_t rt=type, rm=msg;
    size_t minimum=0, maximum=512;
    if (len > sizeof(request.payload)) return -1;
    if (len) memcpy(request.payload,data,len);
    if ((type==0 && (msg==0 || msg==1)) ||
        (type==1 && (msg==0 || msg==2 || msg==4 || msg==0x20 || msg==0x22))) {
        rt=0; rm=1; maximum=0;
    } else if (type==0 && msg==2) minimum=maximum=4;
    else if (type==1 && msg==0x10) { minimum=1; maximum=3; }
    else if (type==1 && (msg==0x11 || msg==0x14)) minimum=maximum=1;
    else if (type==1 && (msg==0x12 || msg==0x13)) minimum=maximum=4;
    printf("TX type=%u msg=%u serial=%u len=%zu\n",type,msg,uart.transaction.next_serial,len);
    if (!t4b_uart_begin(&uart,&request,rt,rm,minimum,maximum,
                        (uint32_t)now_ms(),(uint32_t)timeout_ms)) return -1;
    while (uart.transaction.status==T4B_WAITING && !uart.failed) {
        if (interrupted && !cleanup_phase) return -1;
        t4b_uart_poll(&uart,(uint32_t)now_ms());
        delay_ms(10);
    }
    if (uart.transaction.status!=T4B_DONE || uart.failed) {
        fprintf(stderr,"TRANSACTION failed status=%d transport=%d\n",uart.transaction.status,uart.failed);
        return -1;
    }
    t4b_frame_t *f=&uart.transaction.reply;
    r->type=f->type; r->msg=f->message; r->serial=f->serial; r->len=f->length;
    memcpy(r->data,f->payload,f->length);
    printf("RX type=%u msg=%u serial=%u len=%zu data=",r->type,r->msg,r->serial,r->len);
    for(size_t i=0;i<r->len;i++) printf("%02x",r->data[i]);
    putchar('\n');
    return 0;
}

static int expect_ack(uint8_t type, uint8_t msg, const uint8_t *data, size_t len, const char *label)
{
    struct reply r;
    int rc = command(type, msg, data, len, &r, 4000);
    if (rc) return rc;
    if (r.type != 0 || r.msg != 1 || r.len != 0) {
        fprintf(stderr, "%s: expected generic ACK, got type=%u msg=%u len=%zu\n", label, r.type, r.msg, r.len);
        return -1;
    }
    printf("OK %s\n", label);
    return 0;
}

static int query(uint8_t msg, struct reply *r, const char *label)
{
    int rc = command(1, msg, NULL, 0, r, 3000);
    if (rc) return rc;
    if (r->type != 1 || r->msg != msg) {
        fprintf(stderr, "%s: unexpected response type=%u msg=%u\n", label, r->type, r->msg);
        return -1;
    }
    return 0;
}

static int query_index(uint8_t msg, uint32_t index, int with_name_mode,
                       struct reply *r, const char *label)
{
    uint8_t data[5] = {(uint8_t)(index>>24),(uint8_t)(index>>16),
                       (uint8_t)(index>>8),(uint8_t)index,0};
    int rc=command(1,msg,data,with_name_mode?5:4,r,3000);
    if (rc || r->type!=1 || r->msg!=msg) {
        fprintf(stderr,"%s: unavailable index=%u\n",label,index);
        return -1;
    }
    return 0;
}

/* Keystone strings are UTF-16BE. Reject controls and malformed surrogates;
 * catalogue text is never interpreted as a command or terminal escape. */
static int decode_name(const struct reply *r, char *out, size_t capacity)
{
    size_t used=0;
    if (!r->len || (r->len&1)) return -1;
    for (size_t i=0;i+1<r->len;i+=2) {
        uint32_t cp=((uint32_t)r->data[i]<<8)|r->data[i+1];
        if (!cp) break;
        if (cp>=0xd800 && cp<=0xdbff) {
            if (i+3>=r->len) return -1;
            uint32_t low=((uint32_t)r->data[i+2]<<8)|r->data[i+3];
            if (low<0xdc00 || low>0xdfff) return -1;
            cp=0x10000+((cp-0xd800)<<10)+(low-0xdc00); i+=2;
        } else if (cp>=0xdc00 && cp<=0xdfff) return -1;
        if (cp<32 || cp==127) return -1;
        size_t bytes=cp<0x80?1:cp<0x800?2:cp<0x10000?3:4;
        if (used+bytes>=capacity) return -1;
        if (bytes==1) out[used++]=(char)cp;
        else {
            for (size_t j=bytes-1;j>0;--j) {
                out[used+j]=(char)(0x80|(cp&0x3f)); cp>>=6;
            }
            out[used]=(char)((bytes==2?0xc0:bytes==3?0xe0:0xf0)|cp);
            used+=bytes;
        }
    }
    while (used && out[used-1]==' ') --used;
    out[used]=0;
    return used?0:-1;
}

static uint32_t be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static int wait_ready(void)
{
    int i;
    for (i = 0; i < 40; i++) {
        struct reply r;
        int rc = command(0, 0, NULL, 0, &r, 1000);
        if (!rc && r.type == 0 && r.msg == 1 && r.len == 0) {
            printf("OK ready attempts=%d\n", i + 1);
            return 0;
        }
        delay_ms(100);
    }
    return -1;
}

static int scan_dab(uint32_t *total_out)
{
    struct reply r;
    int searching_seen = 0, terminal_seen = 0, i;
    uint8_t last_status = 0xff, last_found = 0xff;
    if (expect_ack(1, 4, range, sizeof(range), "DAB AutoSearch explicit range")) return -1;
    int64_t started=now_ms();
    for (i = 0; now_ms()-started < 180000 && !interrupted; i++) {
        uint8_t status;
        if (query(0x10, &r, "GetPlayStatus") || r.len < 1) return -1;
        status = r.data[0];
        if (status != last_status) { printf("SCAN status=%u elapsed_ms=%d\n", status, (int)(now_ms()-started)); last_status = status; }
        if (status == 1) {
            searching_seen = 1;
            /* The live T4B NAKs GetSignalStrength while Searching.
             * GetPlayIndex is a service index, not GetFrequency. */
            if (!query(0x14, &r, "GetSearchProgram") && r.len >= 1 && r.data[0] != last_found) {
                last_found = r.data[0];
                printf("SCAN found=%u elapsed_ms=%d\n", last_found, (int)(now_ms()-started));
            }
        } else if (searching_seen && (status == 0 || status == 3)) {
            terminal_seen = 1;
            break;
        }
        if (status>5) return -1;
        delay_ms(250);
    }
    if (!searching_seen || !terminal_seen) {
        fprintf(stderr, "SCAN incomplete searching_seen=%d terminal_seen=%d\n", searching_seen, terminal_seen);
        return -1;
    }
    if (query(0x13, &r, "GetTotalProgram") || r.len != 4) return -1;
    *total_out = be32(r.data);
    printf("RESULT fresh_dab_total=%u search_counter=%u\n", *total_out, last_found == 0xff ? 0 : last_found);
    return 0;
}

static int try_first_service(void)
{
    const uint8_t stereo = 1, volume = 2;
    const uint8_t play[5] = {0, 0, 0, 0, 0};
    struct reply r;
    int i;
    if (expect_ack(1, 0x20, &stereo, 1, "SetStereoMode 1")) return -1;
    if (expect_ack(1, 0x22, &volume, 1, "SetVolume 2")) return -1;
    if (expect_ack(1, 0, play, sizeof(play), "Play DAB index 0")) return -1;
    int64_t started=now_ms();
    for (i = 0; i < 100 && !interrupted; i++) {
        if (query(0x10, &r, "GetPlayStatus") || r.len < 1) return -1;
        printf("PLAY status=%u elapsed_ms=%d\n", r.data[0], (int)(now_ms()-started));
        if (r.data[0] == 0) {
            if (!query(0x15, &r, "GetSignalStrength") && r.len >= 1)
                printf("RESULT signal_strength=%u\n", r.data[0]);
            if (query(0x11,&r,"GetPlayMode") || r.len!=1 || r.data[0]!=0) return -1;
            if (query(0x12,&r,"GetPlayIndex") || r.len!=4 || be32(r.data)!=0) return -1;
            printf("RESULT dab_playing=1 audio_verified=0\n");
            return 0;
        }
        delay_ms(100);
    }
    printf("RESULT dab_playing=0\n");
    return -1;
}

static int catalog_stored(uint32_t total)
{
    if (!total || total>64) { fprintf(stderr,"CATALOG invalid stored_total=%u\n",total); return -1; }
    const char *final=
#ifdef DAB_TEST
        getenv("DAB_CATALOG_PATH")?getenv("DAB_CATALOG_PATH"):
#endif
        "/run/dab-catalog.tsv";
    char temporary[256];
    if (snprintf(temporary,sizeof(temporary),"%s.tmp",final)>=(int)sizeof(temporary)) return -1;
    unlink(final);
    FILE *file=fopen(temporary,"w");
    if (!file) return -1;
    int result=-1;
    struct reply r;
    for (uint32_t index=0;index<total && !interrupted;++index) {
        char name[128]="",ensemble[128]="";
        uint8_t play[5]={0,(uint8_t)(index>>24),(uint8_t)(index>>16),
                         (uint8_t)(index>>8),(uint8_t)index};
        uint32_t frequency=0;
        if (!query_index(0x2d,index,0,&r,"GetProgramName"))
            (void)decode_name(&r,name,sizeof(name));
        if (uart.failed) goto done;
        if (!query_index(0x49,index,0,&r,"GetProgramInfo"))
            printf("CATALOG_INFO index=%u bytes=%zu\n",index,r.len);
        if (uart.failed) goto done;
        if (expect_ack(1,0,play,sizeof(play),"Play catalogue index")) goto done;
        int ready=0;
        for (int attempt=0;attempt<100 && !interrupted;++attempt) {
            if (query(0x10,&r,"GetPlayStatus") || r.len<1) goto done;
            if (r.data[0]==0) { ready=1; break; }
            if (r.data[0]>5) goto done;
            delay_ms(100);
        }
        if (!ready || query(0x11,&r,"GetPlayMode") || r.len!=1 || r.data[0]!=0 ||
            query(0x12,&r,"GetPlayIndex") || r.len!=4 || be32(r.data)!=index) goto done;
        if (!query(0x46,&r,"GetFrequency") && r.len==1 && r.data[0]<41)
            frequency=band3_khz[r.data[0]];
        if (uart.failed) goto done;
        int ensemble_ok=!query_index(0x41,index,1,&r,"GetEnsembleName");
        if (!ensemble_ok && !uart.failed)
            ensemble_ok=!query_index(0x41,index,0,&r,"GetEnsembleName fallback");
        if (uart.failed) goto done;
        if (ensemble_ok) (void)decode_name(&r,ensemble,sizeof(ensemble));
        if (!name[0]) snprintf(name,sizeof(name),"DAB %u",index+1);
        if (fprintf(file,"%u\t%s\t%s\t%u\n",index,name,ensemble,frequency)<0) goto done;
        printf("CATALOG_ENTRY index=%u name=%s ensemble=%s frequency_khz=%u\n",
               index,name,ensemble,frequency);
        if (expect_ack(1,2,NULL,0,"Stop catalogue index")) goto done;
    }
    if (interrupted || fflush(file) || ferror(file)) goto done;
    result=0;
done:
    if (fclose(file)) result=-1;
    if (!result && rename(temporary,final)) result=-1;
    if (result) unlink(temporary);
    printf("CATALOG complete=%d entries=%u path=%s\n",!result,total,final);
    return result;
}

int main(int argc, char **argv)
{
    const uint8_t reset_mode=0;
    struct reply r;
    uint32_t total=0;
    int rc=1, scan=0, play_stored=0, catalog=0, hold_seconds=0;
    if (argc==2 && !strcmp(argv[1],"--inspect")) scan=0;
    else if (argc==2 && !strcmp(argv[1],"--catalog")) catalog=1;
    else if (argc==3 && !strcmp(argv[1],"--play-stored")) {
        char *end; long seconds=strtol(argv[2],&end,10);
        if (!*argv[2] || *end || seconds<5 || seconds>60) return 2;
        play_stored=1; hold_seconds=(int)seconds;
    }
    else if (argc==5 && !strcmp(argv[1],"--scan") &&
             !strcmp(argv[4],"--accept-db-rebuild")) {
        char *end; long a=strtol(argv[2],&end,10);
        if (!*argv[2] || *end || a<0 || a>40) return 2;
        long b=strtol(argv[3],&end,10);
        if (!*argv[3] || *end || b<a || b>40) return 2;
        range[0]=(uint8_t)a; range[1]=(uint8_t)b; scan=1;
    } else {
        puts("Usage: dab-diagnostic --inspect | --catalog | --scan START END --accept-db-rebuild | --play-stored SECONDS");
        puts("Indices 0..40; AutoSearch rebuilds tuner DB. No ClearDB. Use dab-test.sh.");
        return 2;
    }
    if (!getenv("DAB_PREFLIGHT_OK") || strcmp(getenv("DAB_PREFLIGHT_OK"),"1")) {
        fputs("Run through dab-test.sh preflight/power/cleanup harness\n",stderr); return 2;
    }
    signal(SIGINT,on_signal); signal(SIGTERM,on_signal);
    setvbuf(stdout,NULL,_IOLBF,0);
    puts("DAB_DIAGNOSTIC v=2 speakers=disabled clear_db=never");
    if (uart_open()) goto out;
    if (expect_ack(0,1,&reset_mode,1,"SYSTEM_Reset keep database")) goto out;
    delay_ms(1000);
    if (wait_ready()) goto out;
    if (command(0,2,NULL,0,&r,3000) || r.len!=4) goto out;
    printf("MCU version=%u.%u.%u.%u\n",r.data[0],r.data[1],r.data[2],r.data[3]);
    if (query(0x13,&r,"GetTotalProgram") || r.len!=4) goto out;
    total=be32(r.data);
    printf("INVENTORY stored_total=%u fresh=0\n",total);
    if (catalog) { rc=catalog_stored(total)?1:0; goto out; }
    if (play_stored) {
        if (!total) { puts("RESULT stored_dab_total=0; cannot play"); goto out; }
        puts("PLAY source=stored_database fresh=0");
        if (try_first_service()) { rc=11; goto out; }
        printf("PLAY hold_seconds=%d\n", hold_seconds);
        for (int held=0; held<hold_seconds*10 && !interrupted; held++) delay_ms(100);
        rc=interrupted?130:0;
        goto out;
    }
    if (!scan) { rc=0; goto out; }
    printf("SCAN range=%u..%u db_rebuild=explicit\n",range[0],range[1]);
    if (scan_dab(&total)) goto out;
    if (!total) { puts("RESULT no_live_dab_services=1"); rc=10; goto out; }
    rc=try_first_service()?11:0;
out:
    cleanup_phase=1;
    if (uart.fd>=0) {
        int stopped=expect_ack(1,2,NULL,0,"Stop")==0;
        printf("CLEANUP stop_ack=%d hardware_verified=by-harness\n",stopped);
        if (!stopped && rc==0) rc=12;
        t4b_uart_close(&uart);
    }
    return interrupted?130:rc;
}
