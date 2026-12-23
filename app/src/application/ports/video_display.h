#ifndef RADIO_VIDEO_DISPLAY_H
#define RADIO_VIDEO_DISPLAY_H
#include <stdbool.h>
typedef struct {
    void *context;
    /* A false return retains the lease. This only changes UI presentation.
     * KMS operations and waiting for subprocesses belong to the supervisor. */
    bool (*present)(void *,bool active,bool visible);
} video_display_port_t;
#endif
