#ifndef RADIO_VIEW_H
#define RADIO_VIEW_H
#include "core/player.h"
#include "core/catalog.h"
#include "core/controls.h"
#include "lvgl.h"
#include "ui/form.h"
#include "ui/carousel.h"
typedef enum { PAGE_HOME, PAGE_RADIO, PAGE_MUSIC, PAGE_SETTINGS, PAGE_DETAIL } ui_page_t;
typedef struct {
    player_t *player;
    controls_t *controls;
    const radio_catalog_t *catalog;
    lv_obj_t *screen;
    ui_page_t page;
    radio_source_t radio_tab, music_tab;
    unsigned detail, settings_focus, focus[RADIO_SOURCE_COUNT];
    unsigned fm_draft;
    bool scan_requested,scan_running,scan_complete,scan_failed;
    uint32_t rendered_revision, rendered_controls;
    bool dirty, password_tested;
    bool fm_real;
    ui_form_t form;
    carousel_t carousel;
    lv_obj_t *fm_slider_label,*fm_slider;
} radio_view_t;
void radio_view_init(radio_view_t *view, player_t *player, controls_t *controls, const radio_catalog_t *catalog);
void radio_view_input(void *context, input_action_t action, int value, uint32_t now);
void radio_view_refresh(radio_view_t *view);
void radio_view_destroy(radio_view_t *view);
#endif
