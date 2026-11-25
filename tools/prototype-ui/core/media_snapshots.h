#ifndef RADIO_MEDIA_SNAPSHOTS_H
#define RADIO_MEDIA_SNAPSHOTS_H
#include <stdbool.h>
#include <stdint.h>

enum { CD_MAX_TRACKS=99 };
typedef enum { CD_IDLE, CD_READING, CD_ABSENT, CD_READY, CD_PLAYING,
    CD_PAUSED, CD_EJECTING, CD_ERROR, CD_WAITING } cd_state_t;
typedef struct {
    cd_state_t state;
    unsigned first, last, count, track, elapsed, duration;
    unsigned tracks[CD_MAX_TRACKS];
    unsigned durations[CD_MAX_TRACKS];
    bool repeat, shuffle, safe;
    uint32_t revision;
} cd_snapshot_t;
typedef struct {
    bool playing, paused, repeat, shuffle, failed, safe;
    unsigned item, elapsed, duration;
    uint32_t revision;
} sd_play_snapshot_t;

typedef enum { AUDIO_OUTPUT_NONE, AUDIO_OUTPUT_INTERNAL, AUDIO_OUTPUT_BT_WAIT,
    AUDIO_OUTPUT_BT_ACTIVE, AUDIO_OUTPUT_BT_ERROR, AUDIO_OUTPUT_EXTERNAL, AUDIO_OUTPUT_JACK } audio_output_state_t;
#endif
