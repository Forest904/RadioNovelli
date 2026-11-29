#include "services/music_clip.h"
#include <pthread.h>
#include <stdatomic.h>
#include <string.h>

static pthread_mutex_t lock=PTHREAD_MUTEX_INITIALIZER;
static atomic_bool active;
static radio_source_t selected;
static unsigned char clip[MUSIC_WAV_BYTES];
static unsigned offset,phase,observations;
static int64_t sum;
static void little(unsigned char *dst,unsigned value,unsigned bytes)
{ for(unsigned i=0;i<bytes;++i) dst[i]=(unsigned char)(value>>(i*8)); }
bool music_clip_begin(radio_source_t source)
{
    if(source!=RADIO_WEB && source!=RADIO_SD && source!=RADIO_CD) return false;
    pthread_mutex_lock(&lock);
    selected=source; offset=44; phase=observations=0; sum=0;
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
    if(selected==source && atomic_load(&active))
        for(unsigned i=0;i<frames && offset<MUSIC_WAV_BYTES;++i) {
            sum+=(int32_t)pcm[i*2]+pcm[i*2+1]; ++observations; phase+=16000;
            if(phase>=rate) {
                little(clip+offset,(uint16_t)(sum/(2*(int)observations)),2); offset+=2;
                phase-=rate; sum=0; observations=0;
            }
        }
    pthread_mutex_unlock(&lock);
}
bool music_clip_take(unsigned char *wav)
{
    pthread_mutex_lock(&lock);
    bool ready=atomic_load(&active) && offset==MUSIC_WAV_BYTES;
    if(ready) { memcpy(wav,clip,sizeof(clip)); atomic_store(&active,false); offset=0; }
    pthread_mutex_unlock(&lock); return ready;
}
