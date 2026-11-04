#ifndef RADIO_MICROPHONE_H
#define RADIO_MICROPHONE_H
#include <stdbool.h>
#include <stdint.h>
#include <stdatomic.h>
#define MIC_MAX 64
#define MIC_RATE 48000
#define MIC_SECONDS 10
typedef struct { double dc, rms, ac, peak; unsigned clipped; } mic_level_t;
typedef struct { unsigned id, source, boost, filter, frames; char name[64], hash[65]; mic_level_t levels[2]; } mic_record_t;
typedef enum { MIC_IDLE, MIC_RECORDING, MIC_PLAYING, MIC_LOADING, MIC_ERROR } mic_state_t;
typedef struct {
    unsigned revision, count, rejected, elapsed; bool busy, safe, persistent;
    mic_state_t state; char message[192]; mic_record_t records[MIC_MAX];
    mic_level_t levels[2];
} mic_snapshot_t;
typedef struct mic_service mic_service_t;
typedef enum { MIC_REFRESH, MIC_RECORD, MIC_PLAY } mic_command_t;
mic_service_t *mic_start(bool persistent);
bool mic_command(mic_service_t *,mic_command_t,unsigned source,unsigned boost,unsigned filter,unsigned id);
void mic_cancel(mic_service_t *);
/* Atomic lifecycle observation, no storage access or worker join. */
void mic_observe_shutdown(mic_service_t *,bool accepted);
void mic_volume(mic_service_t *,unsigned volume,bool muted);
mic_snapshot_t mic_snapshot(mic_service_t *);
bool mic_close(mic_service_t *);
bool mic_close_observed(mic_service_t *,bool *reaped);
const char *mic_source_name(unsigned source);
/* Strict, bounded S16_LE stereo/48 kHz WAV contract shared by host tests and target. */
bool mic_wav_read(const char *path,mic_record_t *record,int16_t **samples);
bool mic_wav_write(const char *path,const int16_t *samples,unsigned frames);
void mic_levels(const int16_t *samples,unsigned frames,mic_level_t levels[2]);
void mic_hash(const void *data,unsigned size,char out[65]);
/* Backend callback runs on the worker, never in the LVGL thread. */
typedef void (*mic_progress_fn)(void *,unsigned,const mic_level_t *);
bool mic_hardware(bool playback,unsigned source,unsigned boost,unsigned filter,
    int16_t *samples,unsigned frames,atomic_bool *cancel,atomic_uint *volume,
    mic_progress_fn progress,void *context,bool *safe);
#endif
