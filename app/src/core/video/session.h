#ifndef RADIO_VIDEO_SESSION_H
#define RADIO_VIDEO_SESSION_H
#include <stdint.h>
#include <stdbool.h>

typedef enum { VIDEO_FILE, VIDEO_DVD, VIDEO_YOUTUBE, VIDEO_BROWSER_LINK, VIDEO_CAMERA } video_source_kind_t;
typedef struct {
    video_source_kind_t kind;
    union {
        struct { unsigned index,generation; } file;
        struct { unsigned title,generation; } disc;
        struct { uint32_t attempt; } web;
    };
} video_source_t;
typedef enum { VIDEO_MPV, VIDEO_CHROMIUM, VIDEO_PREVIEW } video_engine_t;
typedef enum { VIDEO_IDLE, VIDEO_REQUESTED, VIDEO_ACQUIRING, VIDEO_PREPARING,
    VIDEO_LOADING, VIDEO_BUFFERING, VIDEO_PLAYING, VIDEO_PAUSED,
    VIDEO_STOPPING, VIDEO_RELEASING, VIDEO_UNCERTAIN } video_state_t;
typedef enum { VIDEO_NO_ERROR, VIDEO_SOURCE_ERROR, VIDEO_RUNTIME_ERROR, VIDEO_FORMAT_ERROR,
    VIDEO_DECODER_ERROR, VIDEO_NETWORK_ERROR, VIDEO_SERVICE_ERROR, VIDEO_AUDIO_ERROR,
    VIDEO_DISPLAY_ERROR, VIDEO_PROCESS_ERROR, VIDEO_CLEANUP_ERROR } video_error_kind_t;
typedef struct { video_error_kind_t kind; video_state_t phase; int native_code; } video_error_t;
typedef enum { VIDEO_STOP, VIDEO_BACK, VIDEO_PAUSE, VIDEO_RESUME, VIDEO_SEEK_BACK,
    VIDEO_SEEK_FORWARD, VIDEO_SEEK_PERCENT, VIDEO_SHOW, VIDEO_HIDE } video_action_t;
typedef struct { video_action_t action; unsigned percent; uint64_t session; } video_command_t;
typedef uint32_t video_capabilities_t;
enum { VIDEO_PROCESS=1, VIDEO_OPENED=2, VIDEO_CONFIGURED=4, VIDEO_DECODED=8,
       VIDEO_PRESENTED=16, VIDEO_AUDIO_READY=32, VIDEO_RUNNING=64 };
enum { VIDEO_RELEASE_PROCESS=1, VIDEO_RELEASE_AUDIO=2, VIDEO_RELEASE_DISPLAY=4 };
typedef enum { VIDEO_PENDING, VIDEO_CANCELLED, VIDEO_FINISHED, VIDEO_FAILED } video_outcome_t;
typedef struct {
    uint64_t id;
    video_source_t source;
    video_engine_t engine;
    video_state_t state;
    video_outcome_t outcome;
    video_error_t error;
    video_capabilities_t capabilities;
    unsigned observed,required,released,revision;
    unsigned position_s,duration_s;
    bool controls;
} video_snapshot_t;
typedef struct { video_snapshot_t snapshot; } video_session_t;
typedef struct {
    uint64_t id;
    video_state_t state;
    unsigned observed,released;
    video_outcome_t outcome;
    video_error_kind_t error;
    int native_code;
} video_event_t;

bool video_begin(video_session_t *,video_source_t,uint64_t);
bool video_observe(video_session_t *,video_event_t);
bool video_accepts(const video_snapshot_t *,video_command_t);
#endif
