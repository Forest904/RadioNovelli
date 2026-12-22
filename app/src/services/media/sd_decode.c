#define _POSIX_C_SOURCE 200809L
#include "src/services/media/sd_decode.h"
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswresample/swresample.h>
#include <libavutil/opt.h>
#include <errno.h>
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>

static bool output(const void *data,size_t size)
{ const char *p=data; while(size) { ssize_t n=write(1,p,size); if(n<0 && errno==EINTR) continue; if(n<=0) return false; p+=n; size-=(size_t)n; } return true; }
static int read_file(void *ctx,uint8_t *data,int size)
{ ssize_t n; do { n=read(*(int *)ctx,data,(size_t)size); } while(n<0 && errno==EINTR); return n<0?AVERROR(errno):n?(int)n:AVERROR_EOF; }
static int64_t seek_file(void *ctx,int64_t offset,int whence)
{
    int fd=*(int *)ctx;
    if(whence==AVSEEK_SIZE) { struct stat st; return fstat(fd,&st)?AVERROR(errno):st.st_size; }
    off_t n=lseek(fd,offset,whence&~AVSEEK_FORCE); return n<0?AVERROR(errno):n;
}
static bool allowed(enum AVCodecID id)
{ return id==AV_CODEC_ID_MP3 || id==AV_CODEC_ID_PCM_U8 || id==AV_CODEC_ID_PCM_S16LE || id==AV_CODEC_ID_PCM_S24LE || id==AV_CODEC_ID_PCM_S32LE || id==AV_CODEC_ID_PCM_F32LE; }
typedef struct { uint64_t skip,frames,total; } conversion_t;
static bool emit(SwrContext *swr,AVFrame *frame,conversion_t *state)
{
    float floating[32768*2]; int16_t pcm[1152*2]; uint8_t *out=(uint8_t *)floating;
    int count=swr_convert(swr,&out,32768,frame?(const uint8_t **)frame->extended_data:NULL,frame?frame->nb_samples:0);
    if(count<0) return false;
    state->total+=(unsigned)count;
    unsigned start=state->skip>(unsigned)count?(unsigned)count:(unsigned)state->skip;
    state->skip-=start;
    for(unsigned pos=start;pos<(unsigned)count;) {
        unsigned n=(unsigned)count-pos; if(n>1152) n=1152;
        for(unsigned i=0;i<n*2;++i) {
            float v=floating[pos*2+i]*0.25f; /* Same conservative -12 dB as CD. */
            if(!isfinite(v)) return false;
            if(v>32767.0f/32768.0f) v=32767.0f/32768.0f;
            if(v< -1) v=-1;
            pcm[i]=(int16_t)lrintf(v*32768);
        }
        web_packet_t p={WEB_PACKET_MAGIC,WEB_PACKET_PCM,48000,n};
        if(!output(&p,sizeof(p)) || !output(pcm,n*4)) return false;
        state->frames+=n; pos+=n;
    }
    return true;
}
int sd_decode(int fd,uint64_t offset_frames)
{
    struct stat st;
    if(fstat(fd,&st) || !S_ISREG(st.st_mode) || offset_frames>86400ULL*48000) return 2;
    struct rlimit limit={128*1024*1024,128*1024*1024}; if(setrlimit(RLIMIT_AS,&limit)) return 2;
    av_max_alloc(16*1024*1024);
    AVFormatContext *f=avformat_alloc_context(); AVCodecContext *c=NULL;
    AVPacket *packet=av_packet_alloc(); AVFrame *frame=av_frame_alloc(); SwrContext *swr=NULL;
    unsigned char *buffer=av_malloc(32768); AVIOContext *io=NULL;
    bool ok=false; int stream=-1,rc=0; conversion_t state={.skip=offset_frames};
    int64_t expected=0;
    if(!f || !packet || !frame || !buffer) goto done;
    io=avio_alloc_context(buffer,32768,0,&fd,read_file,NULL,seek_file);
    if(!io) { av_free(buffer); goto done; }
    f->pb=io; f->flags|=AVFMT_FLAG_CUSTOM_IO;
    AVDictionary *options=NULL;
    av_dict_set(&options,"format_whitelist","wav,mp3",0);
    av_dict_set(&options,"protocol_whitelist","",0);
    rc=avformat_open_input(&f,NULL,NULL,&options); av_dict_free(&options);
    if(rc<0 || avformat_find_stream_info(f,NULL)<0) goto done;
    for(unsigned i=0;i<f->nb_streams;++i) if(f->streams[i]->codecpar->codec_type==AVMEDIA_TYPE_AUDIO) { stream=(int)i; break; }
    if(stream<0 || !allowed(f->streams[stream]->codecpar->codec_id)) goto done;
    c=avcodec_alloc_context3(avcodec_find_decoder(f->streams[stream]->codecpar->codec_id));
    if(!c || avcodec_parameters_to_context(c,f->streams[stream]->codecpar)<0) goto done;
    c->thread_count=1;
    if(avcodec_open2(c,c->codec,NULL)<0 || c->sample_rate<8000 || c->sample_rate>96000 || c->ch_layout.nb_channels<1 || c->ch_layout.nb_channels>2) goto done;
    if(c->codec_id!=AV_CODEC_ID_MP3 && f->streams[stream]->duration>0)
        expected=av_rescale_q(f->streams[stream]->duration,f->streams[stream]->time_base,(AVRational){1,48000});
    unsigned duration=f->duration>0?(unsigned)(f->duration/AV_TIME_BASE):0;
    web_packet_t info={WEB_PACKET_MAGIC,SD_PACKET_INFO,duration,0}; if(!output(&info,sizeof(info))) goto done;
    fprintf(stderr,"SD_FORMAT codec=%s rate=%d channels=%d duration=%u seek_frames=%llu output=48000/s16/stereo gain=0.25\n",c->codec->name,c->sample_rate,c->ch_layout.nb_channels,duration,(unsigned long long)offset_frames);
    bool eof=false;
    while(1) {
        rc=av_read_frame(f,packet);
        if(rc==AVERROR_EOF) { eof=true; rc=avcodec_send_packet(c,NULL); }
        else if(rc<0) goto done;
        else {
            if(packet->stream_index!=stream) { av_packet_unref(packet); continue; }
            rc=avcodec_send_packet(c,packet); av_packet_unref(packet);
        }
        if(rc<0 && rc!=AVERROR_EOF) goto done;
        while((rc=avcodec_receive_frame(c,frame))>=0) {
            if(frame->sample_rate!=c->sample_rate || frame->ch_layout.nb_channels!=c->ch_layout.nb_channels || frame->nb_samples>16384) goto done;
            if(!swr) {
                AVChannelLayout stereo=AV_CHANNEL_LAYOUT_STEREO;
                if(swr_alloc_set_opts2(&swr,&stereo,AV_SAMPLE_FMT_FLT,48000,&frame->ch_layout,frame->format,frame->sample_rate,0,NULL)<0 || swr_init(swr)<0) goto done;
            }
            if(!emit(swr,frame,&state)) goto done;
            av_frame_unref(frame);
        }
        if(rc!=AVERROR_EOF && rc!=AVERROR(EAGAIN)) goto done;
        if(eof) break;
    }
    if(!swr || (f->pb && f->pb->error && f->pb->error!=AVERROR_EOF)) goto done;
    while(swr_get_delay(swr,48000)>0) {
        int64_t before=swr_get_delay(swr,48000);
        if(!emit(swr,NULL,&state)) goto done;
        if(swr_get_delay(swr,48000)>=before) break;
    }
    if(!state.total || (expected>0 && llabs((long long)state.total-expected)>4800)) goto done;
    ok=true;
done:
    { web_packet_t end={WEB_PACKET_MAGIC,ok?SD_PACKET_END:WEB_PACKET_ERROR,ok?0:WEB_ERROR_FORMAT,0}; output(&end,sizeof(end)); }
    fprintf(stderr,"SD_DECODE_END ok=%u frames=%llu remaining_skip=%llu\n",ok,(unsigned long long)state.frames,(unsigned long long)state.skip);
    swr_free(&swr); av_frame_free(&frame); av_packet_free(&packet); avcodec_free_context(&c); avformat_close_input(&f);
    if(io) { av_freep(&io->buffer); avio_context_free(&io); }
    return ok?0:1;
}
#ifdef SD_DECODE_STANDALONE
#include <fcntl.h>
int main(int argc,char **argv) { if(argc!=3) return 2; int fd=open(argv[1],O_RDONLY); return fd<0?2:sd_decode(fd,strtoull(argv[2],NULL,10)*48000); }
#endif
