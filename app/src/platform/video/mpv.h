#ifndef RADIO_MPV_H
#define RADIO_MPV_H
#include "src/services/video/mpv_protocol.h"
#include <sys/types.h>
typedef struct {
    video_session_t session;
    mpv_protocol_t protocol;
    uint32_t sent_at,sample_at;
} mpv_backend_t;
bool mpv_step(mpv_backend_t *,int,uint32_t,const video_command_t *,bool *);
bool mpv_close(pid_t,int,int);
#endif
