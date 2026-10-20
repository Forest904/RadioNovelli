#ifndef RADIO_SD_AUDIO_H
#define RADIO_SD_AUDIO_H
#include "services/sd_catalog.h"
#include "platform/cd_audio.h"
#include "platform/fm_scan.h"
typedef struct {
    bool playing, paused, repeat, shuffle, failed, safe;
    unsigned item, elapsed, duration;
    uint32_t revision;
} sd_play_snapshot_t;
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
    bool command_pending;
    cd_command_t command;
    uint32_t request;
    sd_play_snapshot_t snapshot;
} sd_audio_t;
audio_port_t sd_audio_port(sd_audio_t *s,audio_port_t upstream,sd_catalog_t *catalog,fm_scan_t *scan);
bool sd_audio_command(sd_audio_t *s,cd_command_t command);
sd_play_snapshot_t sd_audio_snapshot(sd_audio_t *s);
bool sd_audio_snapshot_try(sd_audio_t *s,sd_play_snapshot_t *snapshot);
void sd_audio_controls(sd_audio_t *s,unsigned volume,bool muted);
bool sd_audio_close(sd_audio_t *s);
#endif
