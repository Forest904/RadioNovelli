#include "src/services/media/music_clip.h"
#include <pthread.h>
#include <stdatomic.h>
#include <string.h>

static pthread_mutex_t lock=PTHREAD_MUTEX_INITIALIZER;
static atomic_bool active;
static atomic_int selected;
static atomic_bool complete;
static unsigned char clip[MUSIC_WAV_BYTES];
static unsigned offset,phase,observations;
static int64_t sum;
static void little(unsigned char *dst,unsigned value,unsigned bytes)
{ for(unsigned i=0;i<bytes;++i) dst[i]=(unsigned char)(value>>(i*8)); }
bool music_clip_begin(radio_source_t source)
{
    if(source<RADIO_FM || source>RADIO_SD) return false;
    pthread_mutex_lock(&lock);
    atomic_store(&selected,source); atomic_store(&complete,false); offset=44; phase=observations=0; sum=0;
    memcpy(clip,"RIFF",4); little(clip+4,MUSIC_WAV_BYTES-8,4);
    memcpy(clip+8,"WAVEfmt ",8); little(clip+16,16,4); little(clip+20,1,2);
    little(clip+22,1,2); little(clip+24,16000,4); little(clip+28,32000,4);
    little(clip+32,2,2); little(clip+34,16,2); memcpy(clip+36,"data",4);
    little(clip+40,MUSIC_WAV_BYTES-44,4); atomic_store(&active,true);
    pthread_mutex_unlock(&lock); return true;
}
void music_clip_cancel(void)
{
    atomic_store(&active,false);
    pthread_mutex_lock(&lock); offset=0; pthread_mutex_unlock(&lock);
}
void music_clip_feed(radio_source_t source,const int16_t *pcm,unsigned frames,unsigned rate)
{
    if(!atomic_load(&active) || (rate!=48000 && rate!=44100) || pthread_mutex_trylock(&lock)) return;
    if(atomic_load(&selected)==(int)source && atomic_load(&active))
        for(unsigned i=0;i<frames && offset<MUSIC_WAV_BYTES;++i) {
            sum+=(int32_t)pcm[i*2]+pcm[i*2+1]; ++observations; phase+=16000;
            if(phase>=rate) {
                little(clip+offset,(uint16_t)(sum/(2*(int)observations)),2); offset+=2;
                phase-=rate; sum=0; observations=0;
            }
        }
    if(offset==MUSIC_WAV_BYTES) atomic_store(&complete,true);
    pthread_mutex_unlock(&lock);
}
bool music_clip_waiting(radio_source_t source)
{
    return atomic_load(&active) && atomic_load(&selected)==(int)source && !atomic_load(&complete);
}
static size_t query_prefix(const char *text,size_t limit)
{
    size_t length=strlen(text);
    if(length<=limit) return length;
    while(limit && ((unsigned char)text[limit]&0xc0)==0x80) --limit;
    return limit;
}
void music_search_query(char *query,size_t size,const char *title,const char *artist)
{
    if(!size) return;
    if(!title) title="";
    if(!artist) artist="";
    size_t available=size-1;
    size_t a=strlen(title),b=strlen(artist);
    if(a && b && available>=3) {
        size_t limit=a+b+1>available && a>available/2 && b>available/2?
            available/2:available-1-(b<available/2?b:available/2);
        a=query_prefix(title,limit);
        b=query_prefix(artist,available-a-1);
    } else {
        a=query_prefix(title,available);
        b=a?0:query_prefix(artist,available);
    }
    memcpy(query,title,a);
    if(a && b) query[a++]=' ';
    memcpy(query+a,artist,b);
    query[a+b]=0;
}
bool music_clip_take(unsigned char *wav)
{
    pthread_mutex_lock(&lock);
    bool ready=atomic_load(&active) && offset==MUSIC_WAV_BYTES;
    if(ready) { memcpy(wav,clip,sizeof(clip)); atomic_store(&active,false); offset=0; }
    pthread_mutex_unlock(&lock); return ready;
}
