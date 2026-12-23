#ifndef RADIO_MPV_PROTOCOL_H
#define RADIO_MPV_PROTOCOL_H
#include "src/core/video/session.h"
#include <stddef.h>
typedef struct {
    char line[2048];
    size_t used;
    bool overflow,failed;
    unsigned next_id,pending;
    video_command_t command;
} mpv_protocol_t;
void mpv_receive(mpv_protocol_t *,video_session_t *,const char *,size_t);
int mpv_encode(mpv_protocol_t *,const video_snapshot_t *,video_command_t,char *,size_t);
#endif
