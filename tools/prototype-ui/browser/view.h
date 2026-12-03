#ifndef RADIO_BROWSER_VIEW_H
#define RADIO_BROWSER_VIEW_H
#include "application/runtime.h"
#include "lvgl.h"
typedef struct {
    app_runtime_t *application;
    browser_snapshot_t observed;
    lv_obj_t *root,*image,*status,*address,*keyboard,*output_button;
    lv_obj_t *startup_youtube;
    char pending_address[2049];
    lv_image_dsc_t frame;
    unsigned rendered, output;
    uint32_t opened_at;
    uint32_t scrollbar_sent_at;
    int32_t scrollbar_y;
    bool scrollbar_dragging, scrollbar_gesture;
    bool portal_mode;
    bool close_requested, keyboard_page, address_editing, owns_image_cache, frame_ack_pending;
    bool start_requested, audio_wait_failed;
    bool connected_search;
    uint64_t expected_generation;
} browser_view_t;
void browser_view_init(browser_view_t *view,app_runtime_t *application);
void browser_view_open(browser_view_t *view,lv_obj_t *screen);
void browser_view_poll(browser_view_t *view,uint32_t now,bool audio_safe);
void browser_view_stop(browser_view_t *view,uint32_t now);
bool browser_view_cleanup(browser_view_t *view);
/* Shutdown has already observed an inactive Browser in its reaped worker.
 * Backend retire/reset is performed by the supervised services worker. */
void browser_view_cleanup_local(browser_view_t *view);
void browser_view_destroy(browser_view_t *view);
#endif
