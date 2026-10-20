#ifndef RADIO_SD_CATALOG_H
#define RADIO_SD_CATALOG_H
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
enum { SD_MAX_FILES=2048, SD_PATH_SIZE=1024 };
/* A queued selection belongs to one insertion/scan, never to a later card. */
static inline unsigned sd_item_request(unsigned generation,unsigned item)
{ return ((generation&0x1fffffu)<<11)|item; }
typedef enum { SD_IDLE, SD_SCANNING, SD_READY, SD_ABSENT, SD_CANCELLED, SD_ERROR } sd_state_t;
typedef struct { char path[SD_PATH_SIZE]; } sd_item_t;
typedef struct {
    sd_state_t state;
    unsigned count, skipped, generation;
    uint32_t revision;
    bool mounted, truncated;
} sd_snapshot_t;
typedef struct {
    pthread_t thread;
    pthread_mutex_t lock;
    atomic_bool quit, cancel, refresh, enabled;
    atomic_uint leases;
    bool running, safe;
    sd_snapshot_t snapshot;
    sd_item_t items[SD_MAX_FILES];
    char root[SD_PATH_SIZE], device[128], disk[128];
    int root_fd;
} sd_catalog_t;
bool sd_catalog_init(sd_catalog_t *s);
void sd_catalog_scan(sd_catalog_t *s);
void sd_catalog_cancel(sd_catalog_t *s);
sd_snapshot_t sd_catalog_snapshot(sd_catalog_t *s);
bool sd_catalog_item(sd_catalog_t *s,unsigned index,char *path,unsigned size);
bool sd_catalog_snapshot_try(sd_catalog_t *s,sd_snapshot_t *snapshot);
/* One lock acquisition keeps the visible page and its generation coherent. */
bool sd_catalog_page_try(sd_catalog_t *s,unsigned first,sd_snapshot_t *snapshot,
                         sd_item_t *items,unsigned capacity);
/* Worker only. Lease pins the mount until the playback worker releases it. */
int sd_catalog_open(sd_catalog_t *s,unsigned index,unsigned *generation);
void sd_catalog_release(sd_catalog_t *s);
bool sd_catalog_valid(sd_catalog_t *s,unsigned generation);
bool sd_catalog_close(sd_catalog_t *s);
/* Same recursive scanner used by the host contract; no mounting. */
bool sd_catalog_walk(sd_catalog_t *s,int directory,const char *prefix,unsigned depth);
#endif
