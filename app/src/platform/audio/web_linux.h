#ifndef RADIO_WEB_LINUX_H
#define RADIO_WEB_LINUX_H
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
/* U15: isolated FFmpeg decoder, HTTP(S) MP3/AAC/HLS, S16_LE stereo 48 kHz,
 * internal speakers only. No automatic retries or autoplay. PCM ring <=384 kB;
 * 1 s prebuffer, 8 s without decoded packets is a stream/network error. */
typedef enum { WEB_CONNECTING, WEB_CONNECTED, WEB_BUFFERING, WEB_LISTENING, WEB_FAILED } web_phase_t;
typedef struct {
    pthread_t thread;
    atomic_bool cancel, done;
    atomic_uint volume;
    atomic_bool muted;
    atomic_int phase, error;
    atomic_uint output; /* Raw Browser only: 0=speaker, 1=Bluetooth. */
    int raw_fd; /* Owned duplicate; -1 keeps legacy network decoder path. */
    bool running, safe, failed, youtube_pcm;
    char url[2049];
} web_linux_t;
void web_linux_init(web_linux_t *web);
bool web_linux_start(web_linux_t *web,const char *url);
bool web_linux_start_pcm(web_linux_t *web,int fd,bool youtube);
void web_linux_stop(web_linux_t *web);
/* Join only after done; never waits on a running worker. */
bool web_linux_poll(web_linux_t *web);
#endif
