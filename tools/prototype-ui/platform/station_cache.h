#ifndef RADIO_STATION_CACHE_H
#define RADIO_STATION_CACHE_H
#include <stdbool.h>
#include <stdint.h>
#include <pthread.h>
#include <stdatomic.h>

enum { STATION_CACHE_MAX=411, STATION_CACHE_DAB_MAX=64 };
typedef enum { STATION_FM=1, STATION_DAB=2 } station_kind_t;
typedef enum { CACHE_MISSING, CACHE_VALID, CACHE_INVALID, CACHE_FOREIGN,
               CACHE_FUTURE, CACHE_RECOVERED } station_cache_status_t;
typedef struct {
    uint32_t key; /* FM kHz or DAB database index, never a stable service ID. */
    unsigned char service_hash[32]; /* DAB raw metadata fingerprint, required. */
    char name[96],ensemble[64];
} station_entry_t;
typedef struct {
    station_kind_t kind;
    uint32_t count;
    uint64_t generation,utc_seconds,monotonic_seconds;
    char boot_id[37];
    station_entry_t entries[STATION_CACHE_MAX];
} station_cache_t;
/* Complete FM scan / complete DAB DB enumeration only. DAB != fresh RF scan.
 * CACHE_RECOVERED reads a valid previous generation after current corruption;
 * it never authorizes a write or silently replaces the bad file. No mount here. */
station_cache_status_t station_cache_load(const char *directory,station_kind_t kind,station_cache_t *out);
bool station_cache_save(const char *directory,const station_cache_t *snapshot);
bool station_cache_dab_hash(const uint8_t info[8],unsigned char hash[32]);
/* One bounded job, no retry loop; the caller snapshots after scanner cleanup. */
typedef struct {
    pthread_t thread;
    atomic_bool done;
    bool running,success,blocked;
    station_cache_t snapshot;
} station_cache_writer_t;
void station_cache_writer_init(station_cache_writer_t *writer);
bool station_cache_writer_start(station_cache_writer_t *writer,const station_cache_t *snapshot);
bool station_cache_writer_poll(station_cache_writer_t *writer);
bool station_cache_writer_close(station_cache_writer_t *writer);
#endif
