#define _POSIX_C_SOURCE 200809L
#include "src/services/media/web_decode.h"
#include <curl/curl.h>
#define MINIMP3_IMPLEMENTATION
#define MINIMP3_ONLY_MP3
#include <minimp3.h>
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

typedef struct {
    mp3dec_t decoder;
    unsigned char input[32768];
    size_t used;
    unsigned rate, frames;
    long status;
    bool connected, rejected;
} decode_t;
static bool output(const void *data,size_t size)
{
    const char *p=data;
    while(size) {
        ssize_t n=write(STDOUT_FILENO,p,size);
        if(n<0 && errno==EINTR) continue;
        if(n<=0) return false;
        p+=n; size-=(size_t)n;
    }
    return true;
}
static size_t header(char *data,size_t size,size_t count,void *context)
{
    decode_t *d=context; size_t n=size*count;
    if(n>=5 && !memcmp(data,"HTTP/",5)) {
        char line[128]; size_t k=n<sizeof(line)-1?n:sizeof(line)-1;
        memcpy(line,data,k); line[k]=0;
        d->status=0; d->rejected=false;
        (void)sscanf(line,"HTTP/%*s %ld",&d->status);
    }
    /* Metadata is not requested; refuse interleaving rather than decode it. */
    if(n>=12 && !strncasecmp(data,"icy-metaint:",12)) d->rejected=true;
    if(n==2 && !memcmp(data,"\r\n",2) && d->status==200) {
        if(d->rejected) return 0;
        web_packet_t packet={WEB_PACKET_MAGIC,WEB_PACKET_CONNECTED,0,0};
        if(!output(&packet,sizeof(packet))) return 0;
        d->connected=true;
        fprintf(stderr,"WEB_HTTP_CONFIRMED status=200\n");
    }
    return n;
}
static size_t body(char *data,size_t size,size_t count,void *context)
{
    decode_t *d=context; size_t n=size*count;
    if(d->status>=300 && d->status<400) return n;
    if(!d->connected || n>sizeof(d->input)-d->used) return 0;
    memcpy(d->input+d->used,data,n); d->used+=n;
    /* Keep enough lookahead for reliable MP3 sync. Memory is bounded. */
    while(d->used>=8192) {
        mp3d_sample_t pcm[MINIMP3_MAX_SAMPLES_PER_FRAME];
        mp3dec_frame_info_t info;
        int frames=mp3dec_decode_frame(&d->decoder,d->input,(int)d->used,pcm,&info);
        if(info.frame_bytes<=0 || (size_t)info.frame_bytes>d->used) return 0;
        memmove(d->input,d->input+info.frame_bytes,d->used-(size_t)info.frame_bytes);
        d->used-=(size_t)info.frame_bytes;
        if(!frames) continue;
        if(info.layer!=3 || (info.hz!=44100 && info.hz!=48000) ||
           info.channels<1 || info.channels>2 || (d->rate && d->rate!=(unsigned)info.hz)) return 0;
        if(!d->rate) fprintf(stderr,"WEB_MP3_CONFIRMED rate=%d channels=%d bitrate=%d\n",info.hz,info.channels,info.bitrate_kbps);
        d->rate=(unsigned)info.hz;
        if(info.channels==1) for(int i=frames-1;i>=0;--i) pcm[2*i]=pcm[2*i+1]=pcm[i];
        web_packet_t packet={WEB_PACKET_MAGIC,WEB_PACKET_PCM,d->rate,(unsigned)frames};
        if(!output(&packet,sizeof(packet)) || !output(pcm,(size_t)frames*4)) return 0;
        d->frames+=(unsigned)frames;
    }
    return n;
}
int web_decode(const char *url)
{
    if(!url || strncmp(url,"http://",7) || strlen(url)>2048) return 2;
    if(curl_global_init(CURL_GLOBAL_DEFAULT)) return 2;
    CURL *curl=curl_easy_init();
    if(!curl) { curl_global_cleanup(); return 2; }
    decode_t d={0}; mp3dec_init(&d.decoder);
    bool configured=true;
#define OPT(k,v) do { if(curl_easy_setopt(curl,k,v)!=CURLE_OK) configured=false; } while(0)
    OPT(CURLOPT_URL,url); OPT(CURLOPT_PROTOCOLS_STR,"http");
    OPT(CURLOPT_REDIR_PROTOCOLS_STR,"http"); OPT(CURLOPT_FOLLOWLOCATION,1L);
    OPT(CURLOPT_MAXREDIRS,4L); OPT(CURLOPT_FAILONERROR,1L);
    OPT(CURLOPT_CONNECTTIMEOUT_MS,10000L); OPT(CURLOPT_LOW_SPEED_LIMIT,1024L);
    OPT(CURLOPT_LOW_SPEED_TIME,8L); OPT(CURLOPT_NOSIGNAL,1L);
    OPT(CURLOPT_PROXY,""); OPT(CURLOPT_USERAGENT,"Radio4G-U15/1");
    OPT(CURLOPT_HEADERFUNCTION,header); OPT(CURLOPT_HEADERDATA,&d);
    OPT(CURLOPT_WRITEFUNCTION,body); OPT(CURLOPT_WRITEDATA,&d);
    CURLcode result=configured?curl_easy_perform(curl):CURLE_FAILED_INIT;
    fprintf(stderr,"WEB_TRANSPORT_END curl=%d http=%ld frames=%u\n",result,d.status,d.frames);
    curl_easy_cleanup(curl); curl_global_cleanup();
    /* A live stream ending is an error, including an HTTP 200 HTML page. */
    return 1;
}
#ifdef WEB_DECODE_STANDALONE
int main(int argc,char **argv) { return argc==2?web_decode(argv[1]):2; }
#endif
