#ifndef RADIO_CATALOG_H
#define RADIO_CATALOG_H
#include "src/core/player/player.h"
#include <stddef.h>
typedef struct { const char *title, *detail; unsigned frequency_khz; } radio_item_t;
typedef struct { const radio_item_t *items; unsigned count; } radio_collection_t;
/* Borrowed, read-only metadata. The supplying service owns its lifetime. */
typedef struct { radio_collection_t sources[RADIO_SOURCE_COUNT]; } radio_catalog_t;
static inline const radio_item_t *radio_catalog_item(const radio_catalog_t *catalog,
                                                    radio_source_t source, unsigned index)
{
    if(source < RADIO_FM || source >= RADIO_SOURCE_COUNT || index >= catalog->sources[source].count)
        return NULL;
    return &catalog->sources[source].items[index];
}
#endif
