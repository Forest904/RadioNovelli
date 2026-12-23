#ifndef RADIO_VIDEO_BACKEND_H
#define RADIO_VIDEO_BACKEND_H
#include "src/core/video/session.h"
/* Delivery is distinct from completion. Only observations advance the session. */
typedef struct {
    void *context;
    bool (*submit)(void *,video_command_t);
    /* Priority path bypasses the normal transport queue, including when full.
     * Stop receives the owning runtime. Only submit receives the worker context. */
    bool (*stop)(void *,video_command_t,uint32_t now);
} video_backend_port_t;
#endif
