#define _POSIX_C_SOURCE 200809L
#include "src/services/media/web_decode.h"
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswresample/swresample.h>
#include <libavutil/opt.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <limits.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <time.h>
#include <unistd.h>
extern const unsigned char radio_web_ca[];
extern const unsigned int radio_web_ca_size;
static int failure=WEB_ERROR_UNREACHABLE;
static bool transport_failure;
static int64_t deadline;
static bool output(const void *data,size_t size)
{
    const char *p=data;
    while(size) { ssize_t n=write(1,p,size); if(n<0 && errno==EINTR) continue;
        if(n<=0) return false;
        p+=n; size-=(size_t)n; }
    return true;
}
static int64_t monotonic(void)
{ struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return (int64_t)t.tv_sec; }
/* Trust is volatile and expires after 24 h. Detect clock jumps as well as POR.
 * The marker is provisioned over the physical serial maintenance connection. */
int radio_web_tls_time_ok(void)
{
    long long wall,mono; char boot[80],current[80];
    const char *path="/run/radio4g-time-trust";
#ifndef RADIO_UI_LINUX
    if(getenv("RADIO_WEB_TEST_TIME_FILE")) path=getenv("RADIO_WEB_TEST_TIME_FILE");
#endif
    FILE *f=fopen(path,"r");
    if(!f) return 0;
    int n=fscanf(f,"%lld %lld %79s",&wall,&mono,boot); fclose(f);
    if(n!=3) return 0;
    f=fopen("/proc/sys/kernel/random/boot_id","r");
    if(!f) return 0;
    int b=fscanf(f,"%79s",current); fclose(f);
    long long elapsed=monotonic()-mono;
    return n==3 && b==1 && !strcmp(boot,current) && elapsed>=0 && elapsed<86400 &&
        llabs((long long)time(NULL)-wall-elapsed)<=5;
}
static int write_time_marker(const char *source)
{
    long long epoch=(long long)time(NULL);
    if(epoch<1767225600LL || epoch>2145916800LL) return 2;
    char boot[80]; FILE *f=fopen("/proc/sys/kernel/random/boot_id","r");
    if(!f) return 1;
    int n=fscanf(f,"%79s",boot); fclose(f); if(n!=1) return 1;
    int fd=open("/run/radio4g-time-trust.tmp",O_WRONLY|O_CREAT|O_TRUNC|O_NOFOLLOW,0600);
    if(fd<0) return 1;
    f=fdopen(fd,"w"); if(!f) { close(fd); return 1; }
    fprintf(f,"%lld %lld %s %s\n",epoch,(long long)monotonic(),boot,source);
    if(fclose(f) || rename("/run/radio4g-time-trust.tmp","/run/radio4g-time-trust")) return 1;
    fprintf(stderr,"WEB_TIME_TRUST source=%s lifetime=86400 rtc_qualified=0\n",source); return 0;
}
int web_attest_time_current(void)
{
    return write_time_marker("ui-manual-confirmed");
}
int web_attest_network_time_current(void)
{
    return write_time_marker("ui-network-ntp");
}
int web_trust_time(const char *value)
{
    char *end; long long epoch=strtoll(value,&end,10);
    if(!*value || *end || epoch<1767225600LL || epoch>2145916800LL) return 2;
    struct timespec t={(time_t)epoch,0};
    if(clock_settime(CLOCK_REALTIME,&t)) return 1;
    return write_time_marker("serial");
}
static int interrupt(void *unused) { (void)unused; return transport_failure || monotonic()>deadline; }
static void logger(void *ctx,int level,const char *fmt,va_list args)
{
    (void)ctx;
    char text[1024]; vsnprintf(text,sizeof(text),fmt,args);
    if(strstr(text,"RADIO_WEB_CLOCK_UNTRUSTED")) failure=WEB_ERROR_CLOCK;
    else if(strstr(text,"certificate") || strstr(text,"Certificate") || strstr(text,"handshake") || strstr(text,"mbedtls_")) failure=WEB_ERROR_TLS;
    if(strstr(text,"HTTP error") || strstr(text,"Failed to open segment") || strstr(text,"Connection refused")) transport_failure=true;
    if(level<=AV_LOG_WARNING) fputs(text,stderr);
}
static int open_io(AVFormatContext *s,AVIOContext **pb,const char *url,int flags,AVDictionary **opts)
{
    if(strncmp(url,"http://",7) && strncmp(url,"https://",8)) return AVERROR_PROTOCOL_NOT_FOUND;
    av_dict_set(opts,"protocol_whitelist","http,https,tcp,tls",0);
    av_dict_set_int(opts,"rw_timeout",WEB_OPEN_IO_US,0);
    av_dict_set(opts,"tls_verify","1",0);
    av_dict_set(opts,"http_persistent","0",0);
    return avio_open2(pb,url,flags,&s->interrupt_callback,opts);
}
int web_decode(const char *url)
{
    if(!url || strlen(url)>2048 || (strncmp(url,"http://",7) && strncmp(url,"https://",8))) return 2;
    struct rlimit limit={128*1024*1024,128*1024*1024};
    if(setrlimit(RLIMIT_AS,&limit)) return 2;
    av_max_alloc(16*1024*1024); av_log_set_callback(logger);
    char ca[]="/tmp/radio4g-ca-XXXXXX";
    int ca_fd=mkstemp(ca); if(ca_fd<0) return 2;
    size_t off=0;
    while(off<radio_web_ca_size) { ssize_t n=write(ca_fd,radio_web_ca+off,radio_web_ca_size-off);
        if(n<=0) { close(ca_fd); unlink(ca); return 2; } off+=(size_t)n; }
    unlink(ca); /* Survives through the fd, disappears even on SIGKILL. */
    char ca_path[64]; snprintf(ca_path,sizeof(ca_path),"/proc/self/fd/%d",ca_fd);
    setenv("RADIO_WEB_CA_INTERNAL",ca_path,1);
#ifndef RADIO_UI_LINUX
    if(getenv("RADIO_WEB_TEST_CA")) setenv("RADIO_WEB_CA_INTERNAL",getenv("RADIO_WEB_TEST_CA"),1);
#endif
    AVFormatContext *f=avformat_alloc_context(); AVCodecContext *c=NULL;
    AVPacket *pkt=av_packet_alloc(); AVFrame *frame=av_frame_alloc(); SwrContext *swr=NULL;
    AVDictionary *opts=NULL; int rc=AVERROR(ENOMEM),stream=-1;
    unsigned long long frames=0; int old_rate=0,old_format=-1; AVChannelLayout old_layout={0};
    const char *phase="setup";
    float peak=0; unsigned long long clipped=0;
    if(!f || !pkt || !frame) goto done;
    deadline=monotonic()+WEB_STARTUP_MS/1000; f->interrupt_callback=(AVIOInterruptCB){interrupt,NULL};
    f->io_open=open_io;
    av_dict_set(&opts,"protocol_whitelist","http,https,tcp,tls",0);
    av_dict_set(&opts,"format_whitelist","mp3,aac,mov,mpegts,hls",0);
    av_dict_set_int(&opts,"rw_timeout",WEB_OPEN_IO_US,0);
    av_dict_set(&opts,"probesize","65536",0);
    av_dict_set(&opts,"analyzeduration","1000000",0);
    av_dict_set(&opts,"max_probe_packets","64",0);
    av_dict_set(&opts,"http_persistent","0",0);
    av_dict_set(&opts,"http_multiple","0",0);
    av_dict_set(&opts,"seg_max_retry","0",0);
    av_dict_set(&opts,"max_reload","3",0);
    av_dict_set(&opts,"m3u8_hold_counters","3",0);
    /* URLs may have opaque suffixes; transport and codec allowlists remain. */
    av_dict_set(&opts,"allowed_extensions","ALL",0);
    av_dict_set(&opts,"extension_picky","0",0);
    phase="open";
    rc=avformat_open_input(&f,url,NULL,&opts); av_dict_free(&opts);
    if(rc<0) goto done;
    web_packet_t connected={WEB_PACKET_MAGIC,WEB_PACKET_CONNECTED,0,0};
    if(!output(&connected,sizeof(connected))) goto done;
    phase="probe";
    rc=avformat_find_stream_info(f,NULL); if(rc<0) goto done;
    /* Lowest declared bandwidth when known, otherwise first supported audio.
     * Selection stays fixed: no adaptive switching or video decoding. */
    int64_t selected_bandwidth=INT64_MAX;
    for(unsigned i=0;i<f->nb_streams;i++) {
        AVCodecParameters *p=f->streams[i]->codecpar;
        if(p->codec_type==AVMEDIA_TYPE_AUDIO && (p->codec_id==AV_CODEC_ID_MP3 || p->codec_id==AV_CODEC_ID_AAC || p->codec_id==AV_CODEC_ID_AAC_LATM)) {
            const AVDictionaryEntry *entry=av_dict_get(f->streams[i]->metadata,"variant_bitrate",NULL,0);
            int64_t bandwidth=entry?strtoll(entry->value,NULL,10):p->bit_rate;
            if(bandwidth<=0) bandwidth=INT64_MAX;
            if(stream<0 || bandwidth<selected_bandwidth) { stream=(int)i; selected_bandwidth=bandwidth; }
        }
    }
    if(stream<0) { failure=WEB_ERROR_FORMAT; goto done; }
    for(unsigned i=0;i<f->nb_streams;i++) if((int)i!=stream) f->streams[i]->discard=AVDISCARD_ALL;
    c=avcodec_alloc_context3(avcodec_find_decoder(f->streams[stream]->codecpar->codec_id));
    if(!c || avcodec_parameters_to_context(c,f->streams[stream]->codecpar)<0) goto done;
    c->thread_count=1;
    phase="decode";
    rc=avcodec_open2(c,c->codec,NULL); if(rc<0) { failure=WEB_ERROR_FORMAT; goto done; }
    fprintf(stderr,"WEB_FORMAT container=%s codec=%s profile=%d stream=%d output=s16-stereo-48000\n",f->iformat->name,c->codec->name,c->profile,stream);
    while(1) {
        deadline=monotonic()+WEB_STREAM_IDLE_MS/1000;
        rc=av_read_frame(f,pkt); if(rc<0) break;
        if(pkt->stream_index!=stream) { av_packet_unref(pkt); continue; }
        rc=avcodec_send_packet(c,pkt); av_packet_unref(pkt);
        if(rc<0) { failure=WEB_ERROR_FORMAT; break; }
        while((rc=avcodec_receive_frame(c,frame))>=0) {
            if((c->codec_id==AV_CODEC_ID_AAC || c->codec_id==AV_CODEC_ID_AAC_LATM) &&
               c->profile!=AV_PROFILE_AAC_LOW && c->profile!=AV_PROFILE_AAC_HE && c->profile!=AV_PROFILE_AAC_HE_V2) {
                failure=WEB_ERROR_FORMAT; goto done;
            }
            if(frame->sample_rate<8000 || frame->sample_rate>96000 || frame->ch_layout.nb_channels<1 || frame->ch_layout.nb_channels>2 || frame->nb_samples>8192) { failure=WEB_ERROR_FORMAT; goto done; }
            if(frame->sample_rate!=old_rate || frame->format!=old_format || av_channel_layout_compare(&frame->ch_layout,&old_layout)) {
                swr_free(&swr); av_channel_layout_uninit(&old_layout);
                AVChannelLayout stereo=AV_CHANNEL_LAYOUT_STEREO;
                rc=swr_alloc_set_opts2(&swr,&stereo,AV_SAMPLE_FMT_FLT,48000,&frame->ch_layout,frame->format,frame->sample_rate,0,NULL);
                if(rc<0 || swr_init(swr)<0) goto done;
                old_rate=frame->sample_rate; old_format=frame->format;
                av_channel_layout_copy(&old_layout,&frame->ch_layout);
                fprintf(stderr,"WEB_INPUT rate=%d channels=%d format=%d profile=%d\n",old_rate,old_layout.nb_channels,old_format,c->profile);
            }
            float floating[49152*2]; int16_t pcm[49152*2]; uint8_t *out=(uint8_t *)floating;
            int count=swr_convert(swr,&out,49152,(const uint8_t **)frame->extended_data,frame->nb_samples);
            if(count<0) { failure=WEB_ERROR_FORMAT; goto done; }
            /* Fixed 6 dB headroom before integer conversion, no automatic gain.
             * MP3/AAC synthesis and resampling can legitimately overshoot 1. */
            for(int i=0;i<count*2;i++) {
                float value=floating[i]*0.5f;
                if(!isfinite(value)) { failure=WEB_ERROR_FORMAT; goto done; }
                if(fabsf(value)>peak) peak=fabsf(value);
                if(value>32767.0f/32768.0f) { value=32767.0f/32768.0f; ++clipped; }
                if(value< -1.0f) { value=-1.0f; ++clipped; }
                pcm[i]=(int16_t)lrintf(value*32768.0f);
            }
            for(int pos=0;pos<count;) {
                unsigned n=(unsigned)(count-pos); if(n>1152) n=1152;
                web_packet_t packet={WEB_PACKET_MAGIC,WEB_PACKET_PCM,48000,n};
                if(!output(&packet,sizeof(packet)) || !output(pcm+pos*2,n*4)) goto done;
                frames+=n; pos+=(int)n;
            }
            av_frame_unref(frame);
        }
        if(rc!=AVERROR(EAGAIN)) { failure=WEB_ERROR_FORMAT; break; }
    }
done:
    if(!transport_failure && failure==WEB_ERROR_UNREACHABLE &&
       (rc==AVERROR_INVALIDDATA || rc==AVERROR_DECODER_NOT_FOUND || rc==AVERROR_DEMUXER_NOT_FOUND || rc==AVERROR_PROTOCOL_NOT_FOUND)) failure=WEB_ERROR_FORMAT;
    if(frames && failure==WEB_ERROR_UNREACHABLE) failure=WEB_ERROR_NETWORK;
    char reason[AV_ERROR_MAX_STRING_SIZE];
    const char *message=av_make_error_string(reason,sizeof(reason),rc);
    fprintf(stderr,"WEB_DECODE_RESULT phase=%s status=%d frames=%llu reason=%s\n",
            phase,failure,frames,message);
    web_packet_t error={WEB_PACKET_MAGIC,WEB_PACKET_ERROR,(unsigned)failure,0}; output(&error,sizeof(error));
    fprintf(stderr,"WEB_DECODE_END error=%d ffmpeg=%d frames=%llu peak=%.6f clipped=%llu gain=0.5\n",failure,rc,frames,peak,clipped);
    swr_free(&swr); av_channel_layout_uninit(&old_layout); av_frame_free(&frame); av_packet_free(&pkt);
    avcodec_free_context(&c); avformat_close_input(&f); av_dict_free(&opts); close(ca_fd);
    return 1;
}
#ifdef WEB_DECODE_STANDALONE
int main(int argc,char **argv) { return argc==2?web_decode(argv[1]):2; }
#endif
