#ifndef RADIO_FAVORITES_H
#define RADIO_FAVORITES_H
#include "src/core/player/catalog.h"
#include "src/core/preferences/personal.h"
#include "src/services/catalogs/web_catalog.h"

typedef struct {
    const radio_catalog_t *radio;
    const web_catalog_t *web;
    const uint8_t (*dab)[DAB_FINGERPRINT_SIZE];
    unsigned dab_count;
    bool dab_verified;
} favorite_catalog_t;

typedef enum { FAVORITE_AVAILABLE, FAVORITE_MISSING, FAVORITE_DAB_UNVERIFIED } favorite_availability_t;
bool favorite_capture(favorite_catalog_t catalog,radio_source_t source,unsigned index,
                      unsigned tuned_khz,const char *rds_name,favorite_t *entry);
favorite_availability_t favorite_resolve(favorite_catalog_t catalog,radio_source_t source,
                                         const favorite_t *entry,unsigned *item,const char **name);
#endif
