#ifndef RADIO_SD_CATALOG_H
#define RADIO_SD_CATALOG_H
#include "src/services/catalogs/sd_catalog_snapshot.h"
#include <pthread.h>
#include <stdatomic.h>
struct sd_catalog {
    pthread_t thread;
    pthread_mutex_t lock;
    atomic_bool quit, cancel, refresh, enabled;
    atomic_uint leases;
    bool running, safe;
    sd_snapshot_t snapshot;
    sd_item_t items[SD_MAX_FILES];
    char root[SD_PATH_SIZE], device[128], disk[128];
    int root_fd;
};
bool sd_catalog_init(sd_catalog_t *s);
void sd_catalog_scan(sd_catalog_t *s);
void sd_catalog_cancel(sd_catalog_t *s);
sd_snapshot_t sd_catalog_snapshot(sd_catalog_t *s);
bool sd_catalog_item(sd_catalog_t *s,unsigned index,char *path,unsigned size);
/* Worker only. Lease pins the mount until the playback worker releases it. */
int sd_catalog_open(sd_catalog_t *s,unsigned index,unsigned *generation);
void sd_catalog_release(sd_catalog_t *s);
bool sd_catalog_valid(sd_catalog_t *s,unsigned generation);
bool sd_catalog_close(sd_catalog_t *s);
/* Same recursive scanner used by the host contract; no mounting. */
bool sd_catalog_walk(sd_catalog_t *s,int directory,const char *prefix,unsigned depth);
#endif
