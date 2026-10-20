#ifndef RADIO_CD_AUDIO_H
#define RADIO_CD_AUDIO_H
#include "core/player.h"
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include "platform/bt_output.h"
#include "platform/fm_scan.h"

enum { CD_MAX_TRACKS=99 };
typedef enum { CD_IDLE, CD_READING, CD_ABSENT, CD_READY, CD_PLAYING,
    CD_PAUSED, CD_EJECTING, CD_ERROR } cd_state_t;
typedef enum { CD_CMD_PAUSE, CD_CMD_RESUME, CD_CMD_PREVIOUS, CD_CMD_NEXT,
    CD_CMD_SEEK_BACK, CD_CMD_SEEK_FORWARD, CD_CMD_REPEAT, CD_CMD_SHUFFLE,
    CD_CMD_EJECT, CD_CMD_REFRESH } cd_command_t;
typedef struct {
    cd_state_t state;
    unsigned first, last, count, track, elapsed, duration;
    unsigned tracks[CD_MAX_TRACKS];
    unsigned durations[CD_MAX_TRACKS];
    bool repeat, shuffle, safe;
    uint32_t revision;
} cd_snapshot_t;
typedef struct {
    audio_port_t upstream;
    fm_scan_t *scan;
    bool deferred;
    pthread_t thread;
    pthread_mutex_t lock;
    atomic_bool cancel, done;
    bool running, selected, stopping, releasing, started, ended, failed;
    bool command_pending;
    cd_command_t command;
    unsigned item;
    int fd;
    int start_lba[CD_MAX_TRACKS], end_lba[CD_MAX_TRACKS];
    unsigned cursor, sector;
    unsigned order[CD_MAX_TRACKS], order_pos, order_count;
    bool pause, repeat, shuffle, active;
    uint32_t request;
    cd_snapshot_t snapshot;
    atomic_uint volume;
    atomic_bool muted;
    struct pcm *sink;
    struct mixer *mixer;
    bt_output_t bt;
    bool bt_mode;
} cd_audio_t;
audio_port_t cd_audio_port(cd_audio_t *cd, audio_port_t upstream, fm_scan_t *scan);
bool cd_audio_command(cd_audio_t *cd, cd_command_t command);
cd_snapshot_t cd_audio_snapshot(cd_audio_t *cd);
void cd_audio_controls(cd_audio_t *cd, unsigned volume, bool muted);
bool cd_audio_close(cd_audio_t *cd);
#endif
