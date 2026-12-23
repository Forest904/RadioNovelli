#ifndef RADIO_LOCAL_PCM_H
#define RADIO_LOCAL_PCM_H
#include "src/platform/media/sd_audio.h"
#include "src/platform/audio/output.h"

typedef struct {
    audio_session_t session;
    output_endpoint_t endpoint;
    int16_t *buffer;
    unsigned capacity,head,count,filtered,old_volume;
    uint32_t progress;
    uint64_t played;
    bool opened,powered,unmuted,buffered,old_mute,volume_retry;
} local_pcm_t;
bool local_pcm_init(local_pcm_t *,unsigned);
bool local_pcm_reset(local_pcm_t *);
bool local_pcm_close(local_pcm_t *);
bool local_pcm_step(local_pcm_t *,sd_audio_t *,unsigned,bool,bool);
void local_pcm_push(local_pcm_t *,const unsigned char *,unsigned);
bool media_decoder(int,bool,unsigned,uint64_t,int *,int *,pid_t *);
bool media_reap(pid_t);
bool media_delay(sd_audio_t *,unsigned);
uint32_t media_ms(void);
void media_sleep(unsigned);
void *local_video_worker(sd_audio_t *,video_source_t);
#endif
