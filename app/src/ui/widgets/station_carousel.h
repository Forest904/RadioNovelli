#ifndef RADIO_STATION_CAROUSEL_H
#define RADIO_STATION_CAROUSEL_H
#include "lvgl.h"

enum { STATION_CARD_SLOTS=5, STATION_CARD_STEP=298 };

typedef struct {
    const char *name;
    unsigned index,frequency;
    bool focused,playing,favorite,favorite_locked;
    const uint8_t *art;
    size_t art_size;
    unsigned art_width,art_height;
} station_card_model_t;

typedef struct {
    void *context;
    station_card_model_t (*item)(void *,unsigned position);
    void (*activate)(void *,unsigned index,unsigned frequency,bool favorite);
} station_carousel_port_t;

typedef struct station_carousel station_carousel_t;
typedef struct {
    station_carousel_t *carousel;
    lv_obj_t *body,*name,*frequency,*star,*star_icon,*icon,*logo;
    lv_image_dsc_t image;
    unsigned index,khz;
    bool favorite;
} station_card_t;

struct station_carousel {
    station_carousel_port_t port;
    lv_obj_t *track;
    station_card_t cards[STATION_CARD_SLOTS];
    unsigned count;
    int32_t scroll;
};

void station_carousel_create(station_carousel_t *,lv_obj_t *,unsigned,int32_t,const char *,
                             station_carousel_port_t);
void station_carousel_focus(station_carousel_t *,unsigned position);
void station_carousel_invalidate_art(station_carousel_t *);
void station_carousel_invalidate_items(station_carousel_t *);
void station_carousel_detach(station_carousel_t *);
#endif
