/* RAM-only reception diagnostic. Never enables amplifier or modifies tuner DB. */
#define _POSIX_C_SOURCE 200809L
#include "src/platform/linux/board_port.h"
#include "src/platform/tuner/t4b_uart.h"
#include "src/services/radio/fm_rds.h"
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
static volatile sig_atomic_t interrupted;
static t4b_uart_t uart={.fd=-1};
static void signal_stop(int signal) { (void)signal; interrupted=1; }
static uint32_t now(void)
{
    struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t);
    return (uint32_t)((uint64_t)t.tv_sec*1000+t.tv_nsec/1000000);
}
static void delay(unsigned ms)
{
    const struct timespec tick={0,10000000};
    uint32_t start=now();
    while(!interrupted && now()-start<ms) nanosleep(&tick,NULL);
}
static bool gpio(board_control_t control,unsigned target)
{
    if(!board_request(control,target)) return false;
    uint32_t start=now();
    do {
        unsigned actual;
        if(board_read(control,&actual) && actual==target) return true;
        struct timespec pause={0,10000000}; nanosleep(&pause,NULL);
    } while(now()-start<500);
    return false;
}
static bool command(uint8_t type,uint8_t message,const uint8_t *data,size_t length,
                    uint8_t reply_type,uint8_t reply_message,size_t min,size_t max)
{
    if(interrupted) return false;
    t4b_frame_t request={.type=type,.message=message,.length=length};
    if(length) memcpy(request.payload,data,length);
    if(!t4b_uart_begin(&uart,&request,reply_type,reply_message,min,max,now(),3000)) return false;
    do { t4b_uart_poll(&uart,now()); delay(10); }
    while(!interrupted && !uart.failed && uart.transaction.status==T4B_WAITING);
    fprintf(stdout,"SURVEY_REPLY command=%02x/%02x status=%u bytes=%zu data=",
            type,message,uart.transaction.status,uart.transaction.reply.length);
    for(size_t i=0;i<uart.transaction.reply.length;++i) printf("%02x",uart.transaction.reply.payload[i]);
    puts("");
    return !interrupted && !uart.failed && uart.transaction.status==T4B_DONE;
}
static bool ack(uint8_t type,uint8_t message,const uint8_t *data,size_t size)
{ return command(type,message,data,size,0,1,0,0); }
static bool query(uint8_t message,size_t min,size_t max)
{ return command(1,message,NULL,0,1,message,min,max); }
static unsigned value(void)
{
    unsigned result=0;
    for(size_t i=0;i<uart.transaction.reply.length;++i)
        result=(result<<8)|uart.transaction.reply.payload[i];
    return result;
}
static bool settled(void)
{
    uint32_t start=now();
    do {
        if(!query(0x10,1,3)) return false;
        if(!uart.transaction.reply.payload[0]) return true;
        delay(200);
    } while(!interrupted && now()-start<45000);
    return false;
}
static bool sample_rds(unsigned frequency)
{
    if(!query(0x12,4,4)) return false;
    unsigned before=value();
    if(!query(0x68,2,2)) return false;
    uint16_t pi=(uint16_t)value();
    if(!pi || pi==0xffff) return false;
    uint8_t name[96],text[384]; size_t name_size,text_size;
    if(!command(1,0x2d,fm_program_name_request,sizeof(fm_program_name_request),1,0x2d,2,sizeof(name))) return false;
    name_size=uart.transaction.reply.length; memcpy(name,uart.transaction.reply.payload,name_size);
    if(!query(0x2e,2,sizeof(text))) return false;
    text_size=uart.transaction.reply.length; memcpy(text,uart.transaction.reply.payload,text_size);
    if(!query(0x68,2,2)) return false;
    uint16_t pi_after=(uint16_t)value();
    if(!query(0x12,4,4)) return false;
    fm_rds_t rds;
    if(!fm_rds_observe(&rds,frequency,before,value(),pi,pi_after,name,name_size,text,text_size)) return false;
    printf("SURVEY_RDS frequency=%u pi=%04x name=%s text=%s\n",frequency,rds.pi,rds.name,rds.text);
    return true;
}
int main(int argc,char **argv)
{
    char *end; unsigned long frequency=0,count=0;
    bool u12=argc==2 && (!strcmp(argv[1],"--u12") || !strcmp(argv[1],"--u12-focus"));
    static const unsigned u12_frequencies[]={89500,98800,90500,99600,101900,104950,104500,106100,87600,98700};
    static const unsigned focus_frequencies[]={97100,97900,94800,89850,98850,101800,
        89500,90500,99600,101900,104950,104500,106100};
    bool focus=u12 && !strcmp(argv[1],"--u12-focus");
    const unsigned *frequencies=focus?focus_frequencies:u12_frequencies;
    size_t frequency_count=focus?sizeof(focus_frequencies)/sizeof(*focus_frequencies):
                                 sizeof(u12_frequencies)/sizeof(*u12_frequencies);
    if(!u12) {
        if(argc!=3) return 2;
        frequency=strtoul(argv[1],&end,10);
        if(!argv[1][0] || *end || frequency<87600 || frequency>107900) return 2;
        count=strtoul(argv[2],&end,10);
        if(!argv[2][0] || *end || count<1 || count>12) return 2;
    }
    setvbuf(stdout,NULL,_IOLBF,0);
    signal(SIGINT,signal_stop); signal(SIGTERM,signal_stop); signal(SIGHUP,signal_stop);
    unsigned observed;
    if(!board_read(BOARD_AMP_POWER,&observed) || observed ||
       !board_read(BOARD_AMP_UNMUTE,&observed) || observed ||
       !board_read(BOARD_AMP_FAULT,&observed) || observed!=1) return 1;
    /* UART exclusive ownership is acquired before changing any tuner GPIO. */
    if(!t4b_uart_open(&uart,"/dev/ttymxc4")) return 1;
    int result=1;
    if(!gpio(BOARD_TUNER_ENABLE,0) || !gpio(BOARD_TUNER_POWER,0) || !gpio(BOARD_TUNER_RESET,0)) goto cleanup;
    delay(100); if(!gpio(BOARD_TUNER_RESET,1)) goto cleanup;
    delay(100); if(!gpio(BOARD_TUNER_POWER,1)) goto cleanup;
    delay(5000);
    const uint8_t reset=0,volume=2,forward=1;
    if(!ack(0,1,&reset,1)) goto cleanup;
    delay(1000);
    if(!ack(0,0,NULL,0) || !command(0,2,NULL,0,0,2,4,4) || value()!=0x0000080a) goto cleanup;
    if(!ack(1,0x22,&volume,1)) goto cleanup;
    unsigned total=u12?(unsigned)(2*frequency_count):(unsigned)count;
    for(unsigned n=0;n<total && !interrupted;++n) {
        if(u12 || !n) {
            unsigned selected=u12?frequencies[n%frequency_count]:(unsigned)frequency;
            uint8_t tune[]={1,(uint8_t)(selected>>24),(uint8_t)(selected>>16),(uint8_t)(selected>>8),(uint8_t)selected};
            if(!ack(1,0,tune,sizeof(tune))) goto cleanup;
        } else if(!ack(1,3,&forward,1)) goto cleanup;
        if(!settled() || !query(0x11,1,1) || value()!=1 || !query(0x12,4,4)) goto cleanup;
        unsigned actual=value();
        printf("SURVEY_CANDIDATE number=%u pass=%u requested=%u frequency=%u audio=unverified\n",
               n,u12?1+n/frequency_count:1,
               u12?frequencies[n%frequency_count]:(unsigned)frequency,actual);
        if(u12 && actual!=frequencies[n%frequency_count]) goto cleanup;
        /* Historical settle capture changed materially several seconds after Play. */
        for(unsigned second=0;second<(u12?4u:8u) && !interrupted;++second) {
            delay(1000);
            if(!query(0x10,1,3) || uart.transaction.reply.payload[0]!=0 ||
               !query(0x15,1,1)) goto cleanup;
            unsigned strength=value();
            if(!query(0x16,1,1)) goto cleanup;
            printf("SURVEY_SAMPLE frequency=%u second=%u strength=%u stereo_raw=%u\n",actual,second+1,strength,value());
        }
        bool rds=sample_rds(actual);
        printf("SURVEY_RESULT frequency=%u rds_same_tune=%u audio=unverified\n",actual,rds);
        if(uart.failed || interrupted) goto cleanup;
    }
    result=interrupted?1:0;
cleanup:
    /* Finish mandatory GPIO cleanup even after a signal or UART failure. */
    interrupted=0;
    if(!uart.failed && uart.transaction.status!=T4B_WAITING) (void)ack(1,2,NULL,0);
    bool off=gpio(BOARD_TUNER_POWER,0);
    off=gpio(BOARD_TUNER_ENABLE,0) && off;
    off=gpio(BOARD_TUNER_RESET,1) && off;
    t4b_uart_close(&uart);
    printf("SURVEY_CLEANUP tuner_safe=%u exit=%d\n",off,off?result:1);
    return off?result:1;
}
