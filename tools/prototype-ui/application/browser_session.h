#ifndef RADIO_BROWSER_SESSION_H
#define RADIO_BROWSER_SESSION_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct browser_session browser_session_t;
typedef struct {
    uint64_t generation;
    unsigned revision;
    bool active, closing, failed;
    int process_id;
    /* Immutable until the UI drops its cache and calls frame_retired. */
    const unsigned char *frame;
    size_t frame_size;
    unsigned frame_height;
    char status[256],url[2049];
} browser_snapshot_t;

browser_session_t *browser_session_create(void);
bool browser_session_command(browser_session_t *session,const char *json);
bool browser_session_text(browser_session_t *session,const char *operation,const char *value);
bool browser_session_open(browser_session_t *session);
void browser_session_stop(browser_session_t *session,uint32_t now);
bool browser_session_frame_presented(browser_session_t *session);
void browser_session_frame_retired(browser_session_t *session);
bool browser_session_reset(browser_session_t *session);
browser_snapshot_t browser_session_snapshot(browser_session_t *session,uint32_t now);
bool browser_session_destroy(browser_session_t *session);
#endif
