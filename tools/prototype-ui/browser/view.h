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
    youtube_search_port_t youtube_search;
    bool youtube_mode,youtube_online,youtube_autosubmit;
    bool youtube_visible,youtube_waiting,youtube_suspended,youtube_rewarm;
    bool youtube_audio_intent;
    bool youtube_audio_reported,youtube_document_reported;
    bool youtube_warm_reported,youtube_resolved,youtube_submit_frame,youtube_play_frame;
    uint32_t youtube_activity,youtube_started_at,youtube_attempt;
    uint32_t youtube_frames,youtube_last_frame,youtube_frame_gap,youtube_frame_sample;
    youtube_player_state_t youtube_state;
    char youtube_query[YOUTUBE_QUERY_BYTES];
    lv_obj_t *go_button,*youtube_title;
    int player_x,player_y;
    unsigned player_width,player_height;
} browser_view_t;
void browser_view_init(browser_view_t *view,app_runtime_t *application);
void browser_view_open(browser_view_t *view,lv_obj_t *screen);
void browser_view_poll(browser_view_t *view,uint32_t now,bool resources_safe,bool audio_safe);
void browser_view_stop(browser_view_t *view,uint32_t now);
void browser_view_youtube_released(browser_view_t *view,uint32_t now);
bool browser_view_cleanup(browser_view_t *view);
/* Shutdown has already observed an inactive Browser in its reaped worker.
 * Backend retire/reset is performed by the supervised services worker. */
void browser_view_cleanup_local(browser_view_t *view);
void browser_view_destroy(browser_view_t *view);
#endif
