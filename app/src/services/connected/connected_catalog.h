#ifndef RADIO_CONNECTED_CATALOG_H
#define RADIO_CONNECTED_CATALOG_H
#include "src/services/connected/connected_client.h"
#include "src/services/catalogs/web_catalog.h"
typedef struct connected_catalog connected_catalog_t;
typedef struct {
    const unsigned char *png;
    size_t bytes;
    unsigned width,height;
} connected_thumbnail_t;
/* Snapshot owns station strings and image bytes until retired by the consumer. */
connected_catalog_t *connected_catalog_fetch(const connected_config_t *,const connected_offer_t *,const atomic_bool *);
void connected_catalog_free(connected_catalog_t *);
web_catalog_t *connected_catalog_web(connected_catalog_t *);
const connected_thumbnail_t *connected_catalog_fm(const connected_catalog_t *,const char *rds,
                                                unsigned pi,unsigned frequency,const char *region);
const connected_thumbnail_t *connected_catalog_web_image(const connected_catalog_t *,const char *id);
bool connected_catalog_write(const connected_catalog_t *,int fd);
connected_catalog_t *connected_catalog_read(int fd);
#endif
