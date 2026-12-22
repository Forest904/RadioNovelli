#ifndef RADIO_BROWSER_SESSION_H
#define RADIO_BROWSER_SESSION_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "src/application/playback/coordinator.h"
#include "src/application/ports/youtube.h"

typedef struct browser_session browser_session_t;
typedef struct {
    uint64_t generation;
    unsigned revision;
    bool active, closing, failed;
    int process_id;
    /* Immutable until the UI drops its cache and calls frame_retired. */
    const unsigned char *frame;
    size_t frame_size;
    unsigned frame_width,frame_height;
    bool frame_rgb565;
    bool video_active;
    bool youtube_ready;
    youtube_player_state_t youtube_state;
    uint32_t youtube_attempt,frame_attempt;
    char status[256],url[2049];
    app_snapshot_t operation;
} browser_snapshot_t;

browser_session_t *browser_session_create(void);
bool browser_session_command(browser_session_t *session,const char *json);
bool browser_session_text(browser_session_t *session,const char *operation,const char *value);
bool browser_session_open(browser_session_t *session);
bool browser_session_open_youtube(browser_session_t *session);
void browser_session_stop(browser_session_t *session,uint32_t now);
bool browser_session_frame_presented(browser_session_t *session);
void browser_session_frame_retired(browser_session_t *session);
bool browser_session_youtube_frame(browser_session_t *,uint32_t attempt,browser_snapshot_t *);
void browser_session_youtube_release_frame(browser_session_t *,bool detach);
bool browser_session_reset(browser_session_t *session);
browser_snapshot_t browser_session_snapshot(browser_session_t *session,uint32_t now);
/* Wait for a published revision; useful to consumers that own a worker thread. */
browser_snapshot_t browser_session_wait_revision(browser_session_t *session,unsigned revision);
bool browser_session_destroy(browser_session_t *session);
#endif
