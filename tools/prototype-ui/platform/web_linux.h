#ifndef RADIO_WEB_LINUX_H
#define RADIO_WEB_LINUX_H
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
/* U15: HTTP MP3 Layer III at 44.1/48 kHz, mono (duplicated) or stereo,
 * decoded to S16_LE stereo, internal speakers only. No TLS, AAC, HLS,
 * playlists, ICY metadata, automatic retries or autoplay. PCM ring <=384 kB;
 * 1 s prebuffer, 8 s without decoded packets is a stream/network error. */
typedef enum { WEB_CONNECTING, WEB_CONNECTED, WEB_BUFFERING, WEB_LISTENING, WEB_FAILED } web_phase_t;
typedef struct {
    pthread_t thread;
    atomic_bool cancel, done;
    atomic_uint volume;
    atomic_bool muted;
    atomic_int phase;
    bool running, safe, failed;
    char url[2049];
} web_linux_t;
void web_linux_init(web_linux_t *web);
bool web_linux_start(web_linux_t *web,const char *url);
void web_linux_stop(web_linux_t *web);
/* Join only after done; never waits on a running worker. */
bool web_linux_poll(web_linux_t *web);
#endif
