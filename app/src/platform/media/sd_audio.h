#ifndef RADIO_SD_AUDIO_H
#define RADIO_SD_AUDIO_H
#include "src/services/catalogs/sd_catalog.h"
#include "src/core/player/media_snapshots.h"
#include "src/platform/media/cd_audio.h"
#include "src/platform/tuner/fm_scan.h"
typedef struct {
    audio_port_t upstream;
    sd_catalog_t *catalog;
    fm_scan_t *scan;
    pthread_t thread;
    pthread_mutex_t lock;
    atomic_bool cancel, done;
    atomic_uint volume;
    atomic_bool muted;
    bool running, selected, stopping, deferred, reported, started;
    bool command_pending,video_pending;
    video_command_t video_command;
    uint64_t video_id;
    unsigned dvd;
    unsigned generation;
    const atomic_uint *disc_generation;
    cd_command_t command;
    uint32_t request;
    sd_play_snapshot_t snapshot;
} sd_audio_t;
audio_port_t sd_audio_port(sd_audio_t *s,audio_port_t upstream,sd_catalog_t *catalog,fm_scan_t *scan);
bool sd_video_command(void *,video_command_t);
bool sd_audio_command(sd_audio_t *s,cd_command_t command);
sd_play_snapshot_t sd_audio_snapshot(sd_audio_t *s);
bool sd_audio_snapshot_try(sd_audio_t *s,sd_play_snapshot_t *snapshot);
void sd_audio_controls(sd_audio_t *s,unsigned volume,bool muted);
bool sd_audio_close(sd_audio_t *s);
#endif
