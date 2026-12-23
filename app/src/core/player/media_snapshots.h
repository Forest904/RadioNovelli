#ifndef RADIO_MEDIA_SNAPSHOTS_H
#define RADIO_MEDIA_SNAPSHOTS_H
#include <stdbool.h>
#include "src/core/video/session.h"
#include <stdint.h>

enum { CD_MAX_TRACKS=99, CD_PIONEER_REARM_MS=20000 };
/* Carry the observed disc identity through queued player transitions. */
static inline unsigned cd_dvd_request(unsigned generation,unsigned title)
{ return 0x80000000u | ((generation&0xffffffu)<<7) | (title&127u); }
static inline bool cd_is_dvd(unsigned item)
{ return (item&0x80000000u)!=0 && (item&127u)>0 && (item&127u)<=99; }
typedef enum { CD_IDLE, CD_READING, CD_ABSENT, CD_READY, CD_PLAYING,
    CD_PAUSED, CD_EJECTING, CD_ERROR, CD_WAITING, CD_DVD_READY, CD_DVD_OPENING,
    CD_DVD_RUNTIME_ERROR, CD_DVD_CANCELLED, CD_DVD_READ_ERROR, CD_DRIVE_ERROR, CD_REARMING } cd_state_t;
typedef struct {
    cd_state_t state;
    unsigned dvd_title, disc_generation;
    unsigned first, last, count, track, elapsed, duration;
    unsigned tracks[CD_MAX_TRACKS];
    unsigned durations[CD_MAX_TRACKS];
    char titles[CD_MAX_TRACKS][96];
    bool repeat, shuffle, safe;
    uint32_t revision;
} cd_snapshot_t;
typedef enum { SD_VIDEO_ERROR_NONE, SD_VIDEO_ERROR_RUNTIME, SD_VIDEO_ERROR_PLAYBACK } sd_video_error_t;
typedef struct {
    bool video, playing, paused, repeat, shuffle, failed, safe;
    sd_video_error_t video_error;
    video_snapshot_t session;
    unsigned item, elapsed, duration;
    uint32_t revision;
} sd_play_snapshot_t;

typedef enum { AUDIO_OUTPUT_NONE, AUDIO_OUTPUT_INTERNAL, AUDIO_OUTPUT_BT_WAIT,
    AUDIO_OUTPUT_BT_ACTIVE, AUDIO_OUTPUT_BT_ERROR, AUDIO_OUTPUT_EXTERNAL, AUDIO_OUTPUT_JACK } audio_output_state_t;
#endif
