#ifndef RADIO_CD_AUDIO_H
#define RADIO_CD_AUDIO_H
#include "src/core/player/player.h"
#include "src/core/audio/equalizer.h"
#include "src/core/player/media_commands.h"
#include "src/core/player/media_snapshots.h"
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include "src/platform/audio/session.h"
#include "src/platform/tuner/fm_scan.h"

typedef struct {
    audio_port_t upstream;
    fm_scan_t *scan;
    bool deferred;
    pthread_t thread,metadata_thread;
    bool metadata_running;
    int metadata_fd;
    atomic_uint disc_generation, probe_generation;
    unsigned refresh_generation;
    unsigned metadata_generation,metadata_first,metadata_last;
    pthread_mutex_t lock;
    atomic_bool cancel, done;
    bool running, selected, stopping, releasing, started, ended, failed;
    bool command_pending;
    cd_command_t command;
    unsigned item;
    output_endpoint_t endpoint;
    int fd;
    bool pioneer_low;
    bool identified_while_not_ready; /* Owned by the CD worker. */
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
    audio_session_t session;
    bool bt_mode;
} cd_audio_t;
audio_port_t cd_audio_port(cd_audio_t *cd, audio_port_t upstream, fm_scan_t *scan);
bool cd_audio_command(cd_audio_t *cd, cd_command_t command);
cd_snapshot_t cd_audio_snapshot(cd_audio_t *cd);
bool cd_audio_snapshot_try(cd_audio_t *cd,cd_snapshot_t *snapshot);
void cd_audio_controls(cd_audio_t *cd, unsigned volume, bool muted);
bool cd_audio_close(cd_audio_t *cd);
#endif
