#ifndef RADIO_SD_CATALOG_SNAPSHOT_H
#define RADIO_SD_CATALOG_SNAPSHOT_H
#include <stdbool.h>
#include <stdint.h>

enum { SD_MAX_FILES=2048, SD_PATH_SIZE=1024 };
static inline unsigned sd_item_request(unsigned generation,unsigned item)
{ return ((generation&0x1fffffu)<<11)|item; }
typedef enum { SD_IDLE, SD_SCANNING, SD_READY, SD_ABSENT, SD_CANCELLED, SD_ERROR } sd_state_t;
typedef enum { SD_AUDIO_FILE, SD_VIDEO_FILE } sd_media_kind_t;
typedef struct { char path[SD_PATH_SIZE]; sd_media_kind_t kind; } sd_item_t;
typedef struct {
    sd_state_t state;
    unsigned count, skipped, generation;
    uint32_t revision;
    bool mounted, truncated;
} sd_snapshot_t;
typedef struct sd_catalog sd_catalog_t;
bool sd_catalog_snapshot_try(sd_catalog_t *s,sd_snapshot_t *snapshot);
bool sd_catalog_page_try(sd_catalog_t *s,unsigned first,sd_snapshot_t *snapshot,
                         sd_item_t *items,unsigned capacity);
bool sd_catalog_port_snapshot(void *context,sd_snapshot_t *snapshot);
bool sd_catalog_port_page(void *context,unsigned first,sd_snapshot_t *snapshot,
                          sd_item_t *items,unsigned capacity);
#endif
