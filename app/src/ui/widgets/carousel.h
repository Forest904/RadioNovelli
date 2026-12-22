#ifndef RADIO_CAROUSEL_H
#define RADIO_CAROUSEL_H
#include "lvgl.h"
#include "src/core/player/catalog.h"
typedef void (*carousel_action_t)(void *context, unsigned index, bool activate);
typedef struct {
    lv_obj_t *track;
    const radio_collection_t *collection;
    unsigned rendered_count;
    unsigned focus;
    carousel_action_t action;
    void *context;
    bool positioning;
} carousel_t;
/* The caller owns state; collection metadata remains borrowed. */
void carousel_create(carousel_t *carousel, lv_obj_t *parent,
                     const radio_collection_t *collection, unsigned focus,
                     int playing, const char *playing_name, const char *quality, const char *unknown_quality,
                     carousel_action_t action, void *context);
void carousel_focus(carousel_t *carousel, unsigned index);
#endif
