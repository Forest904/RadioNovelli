#ifndef RADIO_VIEW_H
#define RADIO_VIEW_H
#include "core/player.h"
#include "core/catalog.h"
#include "core/controls.h"
#include "lvgl.h"
#include "ui/form.h"
#include "ui/carousel.h"
#include "core/wifi.h"
#include "core/cellular.h"
#include "core/bluetooth.h"
#include "services/web_catalog.h"
#include "platform/cd_audio.h"
#include "platform/sd_audio.h"
#include "core/time_policy.h"
#include "services/fm_rds.h"
#include "camera/camera.h"
#include "microphone/microphone.h"
#include "browser/view.h"
typedef struct {
    void *context;
    bool (*command)(void *,cd_command_t);
    sd_play_snapshot_t (*snapshot)(void *);
    void (*scan)(void *);
    void (*cancel)(void *);
} sd_view_port_t;
typedef struct { void *context; bool (*command)(void *,cd_command_t); cd_snapshot_t (*snapshot)(void *); } cd_view_port_t;
typedef enum { PAGE_HOME, PAGE_RADIO, PAGE_MUSIC, PAGE_SETTINGS, PAGE_DETAIL,
    PAGE_CAMERA, PAGE_GALLERY, PAGE_PHOTO, PAGE_CAMERA_DETAILS, PAGE_MICROPHONE, PAGE_BROWSER } ui_page_t;
typedef enum { UI_SAVE_UNCHANGED, UI_SAVE_DIRTY, UI_SAVE_RUNNING,
    UI_SAVE_CONFIRMED, UI_SAVE_UNCONFIRMED } ui_save_state_t;
typedef struct {
    player_t *player;
    browser_view_t browser;
    bool browser_resources_safe, browser_audio_enabled, browser_audio_requested;
    controls_t *controls;
    const radio_catalog_t *catalog;
    lv_obj_t *screen;
    ui_page_t page;
    ui_page_t resume_page;
    bool resume_available;
    radio_source_t radio_tab, music_tab;
    unsigned detail, settings_focus, focus[RADIO_SOURCE_COUNT];
    unsigned fm_draft;
    bool scan_requested,scan_running,scan_complete,scan_failed;
    bool fm_cache_loaded,fm_cache_error;
    uint32_t rendered_revision, rendered_controls;
    bool dirty, password_tested;
    bool fm_real;
    bool dab_legacy_unverified;
    const fm_rds_t *fm_rds;
    fm_rds_t fm_rds_rendered;
    const radio_reception_t *reception;
    radio_reception_t reception_rendered;
    unsigned brightness, timeout_seconds;
    ui_save_state_t save_state;
    unsigned timezone;
    void (*display_change)(void *context, unsigned brightness, unsigned timeout_seconds);
    void *display_context;
    time_status_t (*time_read)(void *context);
    bool (*time_set)(void *context,const char *value,time_status_t *status);
    bool (*time_attest)(void *context,time_status_t *status);
    bool (*time_network)(void *context,time_status_t *status);
    bool (*time_zone)(void *context,unsigned zone);
    void *time_context;
    time_status_t time_status;
    bool time_busy,time_failed;
    bool cellular_requested;
    char cellular_notice[160];
    cellular_action_t cellular_action;
    cellular_port_t cellular_port;
    cellular_state_t cellular;
    bool cellular_available;
    wifi_port_t wifi_port;
    wifi_state_t wifi;
    bool wifi_available;
    wifi_network_t wifi_selected;
    bool wifi_forget_confirm;
    bool wifi_edit,wifi_manual;
    unsigned wifi_field;
    char wifi_notice[160];
    lv_obj_t *wifi_list;
    bt_port_t bluetooth_port;
    bt_state_t bluetooth;
    bool bluetooth_available;
    char bluetooth_selected[128];
    char bluetooth_rows[BT_MAX_DEVICES][128];
    bool bluetooth_forget_confirm;
    lv_obj_t *bluetooth_list;
    web_catalog_t *web;
    cd_view_port_t cd;
    cd_snapshot_t cd_status;
    lv_obj_t *cd_list;
    int32_t cd_scroll;
    sd_catalog_t *sd_catalog;
    sd_view_port_t sd;
    sd_snapshot_t sd_status;
    sd_play_snapshot_t sd_play;
    lv_obj_t *sd_list;
    int32_t sd_scroll;
    uint32_t sd_render_at;
    bool web_real;
    unsigned output_state;
    bool web_roma;
    unsigned web_page[2];
    int32_t web_scroll[2];
    lv_obj_t *web_list;
    ui_form_t form;
    carousel_t carousel;
    lv_obj_t *fm_slider_label,*fm_slider;
    lv_obj_t *display_slider_label;
    cam_snapshot_t camera_status;
    cam_pixels_t *camera_pixels;
    uint32_t camera_preview_number;
    bool camera_available;
    bool (*camera_command)(void *,unsigned,unsigned);
    void *camera_context;
    unsigned camera_request;
    unsigned camera_power_request;
    uint32_t camera_wait_at;
    uint32_t camera_last_completed, camera_flash_until, camera_photo_until;
    bool camera_zoom, camera_delete_confirm;
    lv_image_dsc_t camera_images[CAM_MAX+2];
    lv_obj_t *settings_list;
    lv_obj_t *camera_scroll;
    mic_service_t *microphone;
    bool (*microphone_refresh)(void *);
    void *microphone_refresh_context;
    mic_snapshot_t microphone_status;
    unsigned microphone_source, microphone_boost, microphone_filter, microphone_selected;
    unsigned microphone_request, microphone_power_request;
    uint32_t microphone_wait_at;
} radio_view_t;
void radio_view_init(radio_view_t *view, player_t *player, controls_t *controls, const radio_catalog_t *catalog);
void radio_view_input(void *context, input_action_t action, int value, uint32_t now);
void radio_view_refresh(radio_view_t *view);
void radio_view_destroy(radio_view_t *view);
void radio_view_network_state(radio_view_t *view,const cellular_state_t *cellular,
                              const wifi_state_t *wifi,const bt_state_t *bluetooth);
bool radio_view_camera_state(radio_view_t *view,const cam_snapshot_t *status,
                             const cam_pixels_t *pixels,uint32_t preview_number);
#endif
