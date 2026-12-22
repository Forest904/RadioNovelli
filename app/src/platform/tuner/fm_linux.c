#define _GNU_SOURCE
#include "src/platform/tuner/fm_linux.h"
#include "src/platform/tuner/t4b_trace.h"
static void player_trace(fm_linux_t *f,const char *kind,long a,long b,long c)
{ t4b_trace_record(f->trace,kind,a,b,c,NULL,0); }
static fm_operation_result_t traced_board_poll(fm_linux_t *f,uint32_t now)
{
    f->board.observer=t4b_trace_record; f->board.observer_context=f->trace;
    return fm_board_poll(&f->board,now);
}
static void begin_trace(fm_linux_t *f)
{
    f->trace=t4b_trace_create();
    if(f->trace) ((t4b_trace_t *)f->trace)->player=true;
    f->trace_status=f->trace_step=~0u;
    player_trace(f,"PLAYER_REQUEST",f->trace_request,f->dab_mode,f->dab_mode?f->dab_index:f->frequency);
    if(f->trace) fprintf(stderr,"TUNER_PLAYER_SESSION pid=%ld session=%llu request=%u mode=%s target=%u\n",
        (long)getpid(),(unsigned long long)((t4b_trace_t *)f->trace)->session_ns,
        f->trace_request,f->dab_mode?"DAB":"FM",f->dab_mode?f->dab_index:f->frequency);
}
#include "src/platform/tuner/fm_codec.h"
#include "src/core/player/fm_request.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
static const fm_board_step_t safe[]={
    {BOARD_AMP_UNMUTE,0},{BOARD_AMP_FAULT,1},{BOARD_AMP_POWER,0},
    {BOARD_SPEAKER_L,0},{BOARD_SPEAKER_R,0}
};
static const fm_board_step_t tuner_off[]={
    {BOARD_TUNER_POWER,0},{BOARD_TUNER_ENABLE,0},{BOARD_TUNER_RESET,1}
};
static void cancel(void *context)
{
    fm_linux_t *f=context;
    if(f->trace) ((t4b_trace_t *)f->trace)->cleanup=true;
    player_trace(f,"PLAYER_CANCEL",f->uart.transaction.status,f->uart.sent,f->uart.failed);
    t4b_uart_cancel(&f->uart);
}
static unsigned reply_value(const t4b_frame_t *reply)
{
    unsigned value=0;
    for(size_t i=0;i<reply->length;++i) value=(value<<8)|reply->payload[i];
    return value;
}
static void rds_poll(fm_linux_t *f,uint32_t now)
{
    /* RDS is best effort. A NAK never changes the confirmed FM/audio path. */
    if(!f->rds_started) {
        f->rds_started=true; f->rds_due=now+2000; f->rds_stage=1;
        fprintf(stderr,"FM_RDS_POLL_START khz=%u\n",f->frequency);
    }
    if(f->uart.fd<0 || f->uart.failed) { memset(&f->rds,0,sizeof(f->rds)); return; }
    if((int32_t)(now-f->rds_due)<0) return;
    if(f->rds_stage>=10) { f->rds_stage=1; f->rds_text_size=0; }
    static const uint8_t messages[]={0,0x12,0x68,0x2d,0x2e,0x68,0x2d,0x2e,0x68,0x12};
    unsigned stage=f->rds_stage;
    uint8_t message=messages[stage];
    if(!f->rds_pending) {
        t4b_frame_t request={.type=1,.message=message};
        if(message==0x2d) {
            request.length=sizeof(fm_program_name_request);
            memcpy(request.payload,fm_program_name_request,request.length);
        }
        size_t min=message==0x12?4:message==0x68?2:2;
        size_t max=message==0x12?4:message==0x68?2:message==0x2d?sizeof(f->rds_name):sizeof(f->rds_text);
        if(!t4b_uart_begin(&f->uart,&request,1,message,min,max,now,3000)) {
            fprintf(stderr,"FM_RDS_BEGIN_FAILED khz=%u stage=%u status=%u uart_failed=%u\n",
                    f->frequency,stage,f->uart.transaction.status,f->uart.failed);
            f->rds_stage=10; f->rds_due=now+5000; return;
        }
        f->rds_pending=true;
    }
    t4b_uart_poll(&f->uart,now);
    if(f->uart.transaction.status==T4B_WAITING) return;
    f->rds_pending=false;
    if(f->uart.failed || f->uart.transaction.status!=T4B_DONE) {
        if(!f->uart.failed && (stage==4 || stage==7)) {
            f->rds_text_size=0; ++f->rds_stage; return;
        }
        fprintf(stderr,"FM_RDS_UNAVAILABLE khz=%u stage=%u status=%u\n",
                f->frequency,stage,f->uart.transaction.status);
        memset(&f->rds,0,sizeof(f->rds));
        f->rds_stage=10; f->rds_due=now+5000; return;
    }
    const t4b_frame_t *reply=&f->uart.transaction.reply;
    unsigned value=message==0x12 || message==0x68?reply_value(reply):0;
    if((stage==1 || stage==9) && value!=f->frequency) goto invalid;
    if(stage==1) f->rds_before=value;
    if(stage==2) { if(!value || value==0xffff) goto invalid; f->rds_pi=(uint16_t)value; }
    if((stage==5 || stage==8) && value!=f->rds_pi) goto invalid;
    if(stage==8) f->rds_pi_after=(uint16_t)value;
    if(stage==3) { f->rds_name_size=reply->length; memcpy(f->rds_name,reply->payload,reply->length); }
    if(stage==4) { f->rds_text_size=reply->length; memcpy(f->rds_text,reply->payload,reply->length); }
    if(stage==6 && (reply->length!=f->rds_name_size ||
                     memcmp(reply->payload,f->rds_name,reply->length))) goto invalid;
    if(stage==7 && (reply->length!=f->rds_text_size ||
                     memcmp(reply->payload,f->rds_text,reply->length))) f->rds_text_size=0;
    if(stage==9) {
        if(fm_rds_observe(&f->rds,f->frequency,f->rds_before,value,f->rds_pi,f->rds_pi_after,f->rds_name,f->rds_name_size,f->rds_text,f->rds_text_size) && f->rds.name[0]) {
            if(++f->rds_samples==0) ++f->rds_samples;
            f->rds.sample_generation=f->rds_samples;
            fprintf(stderr,"FM_RDS_VALID sample=%u khz=%u pi=%04x name=%s\n",
                    f->rds_samples,f->rds.frequency,f->rds.pi,f->rds.name);
        }
        else { memset(&f->rds,0,sizeof(f->rds)); fprintf(stderr,"FM_RDS_INVALID khz=%u stage=decode\n",f->frequency); }
    }
    ++f->rds_stage;
    if(stage==9) f->rds_due=now+5000;
    if(stage==4) f->rds_due=now+1000;
    return;
invalid:
    fprintf(stderr,"FM_RDS_INVALID khz=%u stage=%u\n",f->frequency,stage);
    memset(&f->rds,0,sizeof(f->rds));
    f->rds_stage=10; f->rds_due=now+5000;
}
static void reception_poll(fm_linux_t *f,uint32_t now)
{
    /* Share the UART with RDS only at transaction boundaries. Never retune. */
    if(f->rds_pending || (!f->reception_stage && (int32_t)(now-f->reception_due)<0)) return;
    static const uint8_t messages[]={0x11,0x12,0x15,0x48,0x12,0x11};
    if(!f->reception_stage) {
        f->reception_next=(radio_reception_t){.dab=f->dab_mode,
            .identity=f->dab_mode?f->dab_index:f->frequency};
        f->reception_stage=1;
    }
    unsigned stage=f->reception_stage;
    uint8_t message=messages[stage-1];
    if(f->uart.transaction.status!=T4B_WAITING) {
        t4b_frame_t request={.type=1,.message=message};
        size_t size=message==0x12?4:message==0x15?3:1;
        if(!t4b_uart_begin(&f->uart,&request,1,message,size,size,now,1500)) goto invalid;
    }
    t4b_uart_poll(&f->uart,now);
    if(f->uart.transaction.status==T4B_WAITING) return;
    if(f->uart.failed || f->uart.transaction.status!=T4B_DONE) {
        if(!f->uart.failed && (stage==3 || stage==4)) goto next;
        goto invalid;
    }
    unsigned value=reply_value(&f->uart.transaction.reply);
    if(message==0x11 && value!=(f->dab_mode?0u:1u)) goto invalid;
    if(message==0x12 && value!=f->reception_next.identity) goto invalid;
    if(stage==3) {
        f->reception_next.strength=f->uart.transaction.reply.payload[0];
        f->reception_next.strength_valid=true;
    }
    if(stage==4) { f->reception_next.quality=value; f->reception_next.quality_valid=true; }
next:
    if(stage==3 && !f->dab_mode) ++f->reception_stage;
    if(++f->reception_stage<=6) return;
    f->reception=f->reception_next;
    f->reception_stage=0; f->reception_due=now+5000; return;
invalid:
    fprintf(stderr,"FM_RECEPTION_UNAVAILABLE khz=%u stage=%u status=%u uart_failed=%u\n",
            f->frequency,stage,f->uart.transaction.status,f->uart.failed);
    memset(&f->reception,0,sizeof(f->reception));
    f->reception_stage=0; f->reception_due=now+5000;
}
static fm_operation_result_t command(fm_linux_t *f,bool first,uint32_t now,
    t4b_frame_t request,uint8_t type,uint8_t message,size_t minimum,size_t maximum)
{
    if(first && !t4b_uart_begin(&f->uart,&request,type,message,minimum,maximum,now,
                                request.type==1 && request.message>=0x10 && request.message<=0x12?3000:4000)) {
        fprintf(stderr,"FM_UART_BEGIN_FAILED request=%u/%u reply=%u/%u status=%u failed=%u fd=%d\n",
                request.type,request.message,type,message,f->uart.transaction.status,
                f->uart.failed,f->uart.fd);
        return FM_OP_FAILED;
    }
    t4b_uart_poll(&f->uart,now);
    if(f->uart.failed) {
        fprintf(stderr,"FM_UART_FAILED request=%u/%u status=%u sent=%zu errno=%d\n",
                request.type,request.message,f->uart.transaction.status,f->uart.sent,errno);
        return FM_OP_FAILED;
    }
    switch(f->uart.transaction.status) {
        case T4B_DONE:
            fprintf(stderr,"FM_UART_REPLY request=%u/%u reply=%u/%u bytes=%zu\n",
                    request.type,request.message,f->uart.transaction.reply.type,
                    f->uart.transaction.reply.message,f->uart.transaction.reply.length);
            return FM_OP_DONE;
        case T4B_WAITING: return FM_OP_PENDING;
        default:
            fprintf(stderr,"FM_UART_COMMAND_FAILED request=%u/%u status=%u nak=%02x\n",
                request.type,request.message,f->uart.transaction.status,
                f->uart.transaction.status==T4B_NAK?f->uart.transaction.reply.payload[0]:0);
            return FM_OP_FAILED;
    }
}
static fm_operation_result_t operation(void *context,fm_operation_t op,bool first,uint32_t now)
{
    fm_linux_t *f=context;
    if(op==FM_SAFE_AUDIO && first && f->sequence.status==FM_SEQUENCE_STARTING) {
        /* Claim across processes before touching GPIO/mixer. Configuration
         * and the original startup flush remain at FM_SYSTEM_RESET. */
        player_trace(f,"TUNER_ACQUIRE_BEGIN",0,0,0);
        bool acquired=t4b_uart_acquire(&f->uart,"/dev/ttymxc4");
        player_trace(f,"TUNER_ACQUIRE_END",acquired,f->uart.fd,acquired?0:errno);
        if(!acquired) return FM_OP_FAILED;
        f->uart.transaction.observer=t4b_trace_record;
        f->uart.transaction.observer_context=f->trace;
    }
    /* A denied owner must not run hardware cleanup on another session. */
    if(f->uart.fd<0 && f->sequence.status==FM_SEQUENCE_STOPPING) return FM_OP_DONE;
    if(op==FM_STOP_TUNER && !f->uart.configured) return FM_OP_DONE;
    if(op==FM_SAFE_AUDIO || op==FM_TUNER_OFF) {
        if(first) {
            if(op==FM_SAFE_AUDIO) {
                fm_board_begin(&f->board,safe,sizeof(safe)/sizeof(*safe));
                f->mixer_failed=false;
                f->volume_ready=false;
            } else {
                fm_board_begin(&f->board,tuner_off,sizeof(tuner_off)/sizeof(*tuner_off));
            }
        }
        fm_operation_result_t result=traced_board_poll(f,now);
        if(op==FM_TUNER_OFF && result!=FM_OP_PENDING &&
           f->sequence.status==FM_SEQUENCE_STOPPING) t4b_uart_close(&f->uart);
        if(op==FM_SAFE_AUDIO && result!=FM_OP_PENDING) {
            if(!f->mixer.handle && !fm_mixer_open(&f->mixer)) f->mixer_failed=true;
            if(f->pcm_close && !f->pcm_close(f->pcm_context,&f->mixer)) f->mixer_failed=true;
            if(!fm_mixer_route(&f->mixer,false)) f->mixer_failed=true;
            if(f->mixer_failed) return FM_OP_FAILED;
        }
        return result;
    }
    bool gpio=true;
    switch(op) {
        case FM_RESET_LOW: f->single=(fm_board_step_t){BOARD_TUNER_RESET,0}; break;
        case FM_RESET_HIGH: f->single=(fm_board_step_t){BOARD_TUNER_RESET,1}; break;
        case FM_POWER_ON: f->single=(fm_board_step_t){BOARD_TUNER_POWER,1}; break;
        case FM_AMP_POWER: f->single=(fm_board_step_t){BOARD_AMP_POWER,1}; break;
        case FM_AMP_FAULT_RELEASE: f->single=(fm_board_step_t){BOARD_AMP_FAULT,0}; break;
        case FM_UNMUTE: f->single=(fm_board_step_t){BOARD_AMP_UNMUTE,1}; break;
        default: gpio=false; break;
    }
    if(gpio && (f->endpoint==OUTPUT_JACK || f->endpoint==OUTPUT_BLUETOOTH) &&
       (op==FM_AMP_POWER || op==FM_AMP_FAULT_RELEASE || op==FM_UNMUTE)) return FM_OP_DONE;
    if(gpio) {
        if(first) fm_board_begin(&f->board,&f->single,1);
        return traced_board_poll(f,now);
    }
    if(op==FM_ROUTE) {
        f->volume_ready=false;
        if(f->desired_output) {
            if(first) {
                f->endpoint=f->desired_output(false);
                unsigned external=f->endpoint==OUTPUT_EXTERNAL;
                f->relays[0]=(fm_board_step_t){BOARD_SPEAKER_L,external};
                f->relays[1]=(fm_board_step_t){BOARD_SPEAKER_R,external};
                fm_board_begin(&f->board,f->relays,2);
            }
            fm_operation_result_t switched=traced_board_poll(f,now);
            if(switched!=FM_OP_DONE) return switched;
        }
        if(!fm_codec_initialize()) return FM_OP_FAILED;
        bool ok=f->pcm_route?f->pcm_route(f->pcm_context,&f->mixer):fm_mixer_route(&f->mixer,true);
        return ok?FM_OP_DONE:FM_OP_FAILED;
    }
    if(op==FM_VOLUME) {
        bool ok=f->output_volume?f->output_volume(&f->mixer,f->endpoint,f->volume,f->muted):
                                 fm_mixer_volume(&f->mixer,f->volume,f->muted);
        f->volume_ready=f->volume_applied=ok;
        return ok?FM_OP_DONE:FM_OP_FAILED;
    }
    t4b_frame_t request={0}; uint8_t type=0,message=1; size_t minimum=0,maximum=0;
    switch(op) {
        case FM_SYSTEM_RESET:
            if(first && !t4b_uart_configure(&f->uart)) {
                fprintf(stderr,"FM_UART_OPEN_FAILED errno=%d\n",errno);
                return FM_OP_FAILED;
            }
            request.message=1; request.length=1; break;
        case FM_READY: request.message=0; break;
        case FM_VERSION: request.message=2; message=2; minimum=maximum=4; break;
        case FM_DAB_STEREO:
            if(!f->dab_mode) return FM_OP_DONE;
            request.type=1; request.message=0x20; request.length=1; request.payload[0]=1;
            break;
        case FM_TUNER_VOLUME: request.type=1; request.message=0x22;
            request.length=1; request.payload[0]=2; break;
        case FM_DAB_DATABASE:
            if(!f->dab_mode) return FM_OP_DONE;
            if(first) f->dab_identity_stage=0;
            /* Read stored database, never AutoSearch/ClearDB. A host catalog
             * is not evidence that this unit contains the selected index. */
            request.type=type=1; request.message=message=0x13;
            minimum=maximum=4;
            if(f->dab_identity_required && f->dab_identity_stage>0 && f->dab_identity_stage<5) {
                unsigned stage=f->dab_identity_stage;
                request.message=message=(stage==1 || stage==4)?0x49:stage==2?0x2d:0x41;
                request.length=(stage==1 || stage==4)?4:5;
                for(unsigned i=0;i<4;++i) request.payload[i]=(uint8_t)(f->dab_index>>(24-i*8));
                minimum=(stage==1 || stage==4)?DAB_INFO_SIZE:2;
                maximum=(stage==1 || stage==4)?DAB_INFO_SIZE:96;
            }
            first=first || f->uart.transaction.status!=T4B_WAITING;
            break;
        case FM_TUNE:
            request.type=1; request.length=5; request.payload[0]=f->dab_mode?0:1;
            for(unsigned i=0;i<4;++i) request.payload[i+1]=
                (uint8_t)((f->dab_mode?f->dab_index:f->frequency)>>(24-i*8));
            break;
        case FM_SEARCH:
            if(!f->search_direction) return FM_OP_DONE;
            request.type=1; request.message=3; request.length=1;
            request.payload[0]=f->search_direction>0?1:0;
            if(first) fprintf(stderr,"FM_SEARCH direction=%d from_khz=%u\n",f->search_direction,f->frequency);
            break;
        case FM_STOP_TUNER:
            if(f->uart.fd<0 || f->uart.failed) return FM_OP_DONE; /* Power-off is mandatory next. */
            request.type=1; request.message=2; break;
        case FM_CHECK_SEARCH:
            if(!f->search_direction) return FM_OP_DONE;
            /* fall through */
        case FM_CHECK_TUNE:
            if(first) { f->query=0; f->query_wait=false; }
            if(f->query_wait) {
                if(now-f->query_since<200) return FM_OP_PENDING;
                f->query_wait=false;
            }
            request.type=type=1; request.message=message=(uint8_t)(0x10+f->query);
            minimum=f->query==2?4:1;
            maximum=f->query==0?3:minimum;
            first=first || f->uart.transaction.status!=T4B_WAITING;
            break;
        default: return FM_OP_FAILED;
    }
    fm_operation_result_t result=command(f,first,now,request,type,message,minimum,maximum);
    if(op==FM_DAB_DATABASE && result==FM_OP_DONE) {
        if(f->dab_identity_required) {
            unsigned stage=f->dab_identity_stage;
            const t4b_frame_t *reply=&f->uart.transaction.reply;
            bool valid=false;
            if(stage==0 || stage==5) valid=reply_value(reply)==f->dab_expected_total &&
                f->dab_expected_total<=DAB_SERVICES_MAX && f->dab_index<f->dab_expected_total;
            else if(stage==1 || stage==4) valid=dab_info_equal(f->dab_expected_info,reply->payload);
            else {
                char text[96]={0};
                valid=t4b_text_decode(text,sizeof(text),reply->payload,reply->length) &&
                    !strcmp(text,stage==2?f->dab_expected_name:f->dab_expected_ensemble);
            }
            if(!valid) {
                fprintf(stderr,"DAB_IDENTITY_MISMATCH index=%u stage=%u play_blocked=1\n",f->dab_index,stage);
                return FM_OP_FAILED;
            }
            if(++f->dab_identity_stage<6) return FM_OP_PENDING;
            fprintf(stderr,"DAB_IDENTITY_VERIFIED index=%u total=%u\n",f->dab_index,f->dab_expected_total);
            return FM_OP_DONE;
        }
        unsigned total=reply_value(&f->uart.transaction.reply);
        bool present=total<=64 && f->dab_index<total;
        fprintf(stderr,"DAB_DATABASE stored_total=%u requested_index=%u present=%u fresh=0\n",
                total,f->dab_index,present);
        if(!present) return FM_OP_FAILED;
    }
    if(op==FM_VERSION && result==FM_OP_DONE) {
        const uint8_t expected[]={0,0,8,10};
        if(memcmp(f->uart.transaction.reply.payload,expected,sizeof(expected)))
            return FM_OP_FAILED;
    }
    if((op!=FM_CHECK_TUNE && op!=FM_CHECK_SEARCH) || result!=FM_OP_DONE) return result;
    const uint8_t *data=f->uart.transaction.reply.payload;
    if(f->query==0 && data[0]!=0) {
        if(data[0]!=1 && data[0]!=2) return FM_OP_FAILED;
        f->query_wait=true; f->query_since=now;
        return FM_OP_PENDING;
    }
    if(f->query==1 && data[0]!=(f->dab_mode?0:1)) return FM_OP_FAILED;
    if(f->query==2) {
        unsigned actual=((unsigned)data[0]<<24)|((unsigned)data[1]<<16)|((unsigned)data[2]<<8)|data[3];
        if(f->dab_mode) {
            if(actual!=f->dab_index) return FM_OP_FAILED;
            fprintf(stderr,"DAB_INDEX_CONFIRMED index=%u\n",actual);
            return FM_OP_DONE;
        }
        if(!fm_frequency_valid(actual) ||
           (op==FM_CHECK_TUNE && actual!=f->frequency) ||
           (op==FM_CHECK_SEARCH && actual==f->frequency) ||
           (op==FM_CHECK_SEARCH && f->search_direction==2 &&
            (actual>f->target+FM_NEAR_RADIUS_KHZ ||
             actual+FM_NEAR_RADIUS_KHZ<f->target))) return FM_OP_FAILED;
        f->frequency=actual;
        fprintf(stderr,"FM_FREQUENCY_CONFIRMED khz=%u search=%d\n",actual,op==FM_CHECK_SEARCH?f->search_direction:0);
        return FM_OP_DONE;
    }
    ++f->query; return FM_OP_PENDING;
}
void fm_linux_init(fm_linux_t *f)
{
    memset(f,0,sizeof(*f)); f->uart.fd=-1; f->volume=33;
    fm_sequence_init(&f->sequence,(fm_sequence_port_t){f,operation,cancel});
}
bool fm_linux_start(fm_linux_t *f,unsigned frequency)
{
    return fm_linux_search(f,frequency,0);
}
bool fm_linux_search(fm_linux_t *f,unsigned frequency,int direction)
{
    if(!fm_frequency_valid(frequency) || direction<-1 || direction>2) return false;
    if(!fm_sequence_start(&f->sequence)) return false;
    f->dab_mode=false;
    memset(&f->reception,0,sizeof(f->reception)); f->reception_stage=0; f->reception_due=0;
    memset(&f->rds,0,sizeof(f->rds));
    f->rds_started=f->rds_pending=false; f->rds_stage=0;
    f->rds_trace_due=0;
    f->target=frequency;
    f->frequency=direction==2 && frequency>FM_MIN_KHZ+FM_NEAR_RADIUS_KHZ?
        frequency-FM_NEAR_RADIUS_KHZ:direction==2?FM_MIN_KHZ:frequency;
    f->search_direction=direction; begin_trace(f); return true;
}
bool fm_linux_start_dab(fm_linux_t *f,unsigned index)
{
    if(index>=64 || !fm_sequence_start(&f->sequence)) return false;
    f->dab_mode=true; f->dab_index=index; f->frequency=0;
    memset(&f->reception,0,sizeof(f->reception)); f->reception_stage=0; f->reception_due=0;
    f->search_direction=0;
    f->rds_started=f->rds_pending=false; f->rds_stage=10;
    memset(&f->rds,0,sizeof(f->rds));
    begin_trace(f);
    return true;
}
void fm_linux_stop(fm_linux_t *f)
{
    f->rerouting=false;
    if(f->trace) ((t4b_trace_t *)f->trace)->cleanup=true;
    player_trace(f,"PLAYER_STOP",f->uart.transaction.status,f->rds_pending,f->reception_stage);
    memset(&f->reception,0,sizeof(f->reception)); f->reception_stage=0;
    memset(&f->rds,0,sizeof(f->rds));
    f->rds_stage=10; f->rds_pending=false;
    f->volume_ready=false;
    fm_sequence_stop(&f->sequence);
}
void fm_linux_poll(fm_linux_t *f,uint32_t now)
{
    if(f->sequence.status==FM_SEQUENCE_PLAYING && f->desired_output &&
       (f->rerouting || f->endpoint!=f->desired_output(false) ||
        (f->pcm_route_needed && f->pcm_route_needed(f->pcm_context)))) {
        f->volume_ready=false;
        if(!f->rerouting) { fm_board_begin(&f->board,safe,sizeof(safe)/sizeof(*safe)); f->rerouting=true; }
        fm_operation_result_t state=traced_board_poll(f,now);
        if(state==FM_OP_PENDING) return;
        f->rerouting=false;
        if(state==FM_OP_FAILED || !f->pcm_close(f->pcm_context,&f->mixer) ||
           !fm_mixer_route(&f->mixer,false)) {
            f->sequence.start_failed=true;
            fm_linux_stop(f);
        } else fm_sequence_restart_route(&f->sequence);
    }
    if((f->sequence.status==FM_SEQUENCE_STARTING || f->sequence.status==FM_SEQUENCE_PLAYING) &&
       f->pcm_step && !f->pcm_step(f->pcm_context)) {
        f->sequence.start_failed=true;
        fm_linux_stop(f);
    }
    fm_sequence_poll(&f->sequence,now);
    if(f->trace_status!=(unsigned)f->sequence.status || f->trace_step!=f->sequence.step) {
        player_trace(f,"PLAYER_SEQUENCE",f->sequence.status,f->sequence.step,now);
        f->trace_status=f->sequence.status; f->trace_step=f->sequence.step;
    }
    if(f->sequence.status==FM_SEQUENCE_PLAYING) {
        /* FM strength query 0x15 times out on the live T4B, poisoning the
         * UART for later RDS retries. DAB quality uses a separate path. */
        if(f->dab_mode) reception_poll(f,now);
        if(!f->reception_stage && !f->dab_mode) rds_poll(f,now);
        if(!f->dab_mode && (int32_t)(now-f->rds_trace_due)>=0) {
            fprintf(stderr,"FM_RDS_POLL_STATE khz=%u reception_stage=%u rds_stage=%u pending=%u uart_status=%u failed=%u\n",
                    f->frequency,f->reception_stage,f->rds_stage,f->rds_pending,
                    f->uart.transaction.status,f->uart.failed);
            f->rds_trace_due=now+10000;
        }
    }
    if(f->sequence.status==FM_SEQUENCE_STOPPED || f->sequence.status==FM_SEQUENCE_ERROR ||
       f->sequence.status==FM_SEQUENCE_FAULT) {
        t4b_uart_close(&f->uart); /* Also release after a bounded cleanup timeout. */
        if(f->pcm_close && f->mixer.handle && !f->pcm_close(f->pcm_context,&f->mixer))
            f->sequence.status=FM_SEQUENCE_FAULT;
        fm_mixer_close(&f->mixer);
        if(f->trace) {
            ((t4b_trace_t *)f->trace)->cleanup=true;
            player_trace(f,"PLAYER_RELEASE",f->sequence.status,f->uart.fd,f->sequence.cleanup_failed);
            f->uart.transaction.observer=NULL; f->uart.transaction.observer_context=NULL;
            f->board.observer=NULL; f->board.observer_context=NULL;
            t4b_trace_finish(f->trace); f->trace=NULL;
        }
    }
}
