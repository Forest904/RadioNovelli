#ifndef RADIO_VIEW_H
#define RADIO_VIEW_H
#include "application/update_status.h"
#include "core/equalizer.h"
#include "core/personal.h"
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
#include "services/web_directory.h"
#include "services/sd_catalog_snapshot.h"
#include "core/media_commands.h"
#include "core/media_snapshots.h"
#include "core/time_policy.h"
#include "services/fm_rds.h"
#include "camera/camera.h"
#include "microphone/microphone.h"
#include "browser/view.h"
#include "application/runtime.h"
typedef struct {
    void *context;
    bool (*command)(void *,cd_command_t);
    sd_play_snapshot_t (*snapshot)(void *);
    void (*scan)(void *);
    void (*cancel)(void *);
    bool (*snapshot_try)(void *,sd_play_snapshot_t *);
} sd_view_port_t;
typedef struct { void *context; bool (*command)(void *,cd_command_t); cd_snapshot_t (*snapshot)(void *);
    bool (*snapshot_try)(void *,cd_snapshot_t *); } cd_view_port_t;
typedef enum { PAGE_HOME, PAGE_RADIO, PAGE_MUSIC, PAGE_SETTINGS, PAGE_DETAIL,
    PAGE_CAMERA, PAGE_GALLERY, PAGE_PHOTO, PAGE_CAMERA_DETAILS, PAGE_MICROPHONE, PAGE_BROWSER } ui_page_t;
typedef app_save_state_t ui_save_state_t;
#define UI_SAVE_UNCHANGED APP_SAVE_UNCHANGED
#define UI_SAVE_DIRTY APP_SAVE_DIRTY
#define UI_SAVE_RUNNING APP_SAVE_RUNNING
#define UI_SAVE_CONFIRMED APP_SAVE_CONFIRMED
#define UI_SAVE_UNCONFIRMED APP_SAVE_UNCONFIRMED
typedef struct {
    player_t *player;
    app_runtime_t *application;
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
    uint32_t rendered_revision, rendered_controls;
    bool dirty, password_tested;
    bool fm_real;
    bool dab_legacy_unverified;
    bool dab_scan_confirm;
    uint64_t dab_revision;
    const fm_rds_t *fm_rds;
    fm_rds_t fm_rds_rendered;
    const radio_reception_t *reception;
    radio_reception_t reception_rendered;
    personal_t personal;
    const uint8_t (*dab_favorite_keys)[DAB_FINGERPRINT_SIZE];
    unsigned dab_favorite_count;
    unsigned favorite_selection, preset_selection;
    int32_t favorite_scroll, preset_scroll;
    lv_obj_t *favorite_list, *preset_list;
    bool personal_persistent, favorites_open, favorites_edit, presets_edit;
    const char *favorite_notice, *preset_notice;
    eq_preferences_t eq;
    eq_output_t eq_profile;
    bool tuner_pcm_active,manual_jack,bt_ready,sensed_jack,jack_detect;
    void (*jack_change)(int);
    lv_obj_t *eq_sliders[EQ_BANDS], *eq_labels[EQ_BANDS];
    void (*eq_change)(eq_preferences_t);
    unsigned brightness, timeout_seconds;
    ui_save_state_t save_state;
    unsigned timezone;
    void (*display_change)(void *context, unsigned brightness, unsigned timeout_seconds);
    void *display_context;
    time_status_t time_status;
    bool time_busy,time_failed;
    bool cellular_requested;
    char cellular_notice[160];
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
    bt_state_t bluetooth;
    bool bluetooth_available;
    char bluetooth_selected[128];
    char bluetooth_rows[BT_MAX_DEVICES][128];
    bool bluetooth_forget_confirm;
    lv_obj_t *bluetooth_list;
    web_catalog_t *web;
    void *art_context;
    const uint8_t *(*station_art)(void *,const char *,const fm_rds_t *,size_t *,unsigned *,unsigned *);
    lv_image_dsc_t station_image;
    void *connected_context;
    void (*support_enable)(void *,bool);
    bool (*update_request)(void *,update_action_t,const char *);
    const char *app_version;
    update_status_t update;
    bool (*music_request)(void *,radio_source_t);
    char music_result[512],music_query[256];
    char artist_card[512];
    ui_page_t artist_origin;
    ui_page_t browser_return;
    cd_view_port_t cd;
    cd_snapshot_t cd_status;
    bool cd_watch_active, cd_insertion_armed;
    lv_obj_t *cd_list;
    int32_t cd_scroll;
    sd_catalog_t *sd_catalog;
    sd_view_port_t sd;
    sd_snapshot_t sd_status;
    sd_play_snapshot_t sd_play;
    char sd_play_path[SD_PATH_SIZE];
    unsigned sd_play_path_item,sd_play_path_generation;
    lv_obj_t *sd_list;
    int32_t sd_scroll;
    bool sd_page_pending, video_controls, sd_selection_valid;
    unsigned sd_selection;
    uint32_t sd_render_at;
    bool web_real;
    unsigned output_state;
    bool web_roma;
    bool directory_open, directory_filters, directory_busy;
    unsigned directory_selected, directory_filter;
    bool directory_values;
    web_directory_query_t directory_query;
    web_directory_page_t directory_page;
    char directory_playing[257];
    bool (*directory_request)(void *,const web_directory_query_t *);
    void (*directory_play)(void *,const web_directory_station_t *);
    void *directory_audio;
    unsigned web_page[2];
    int32_t web_scroll[2];
    lv_obj_t *web_list;
    ui_form_t form;
    carousel_t carousel;
    lv_obj_t *fm_slider_label,*fm_slider;
    lv_obj_t *display_slider_label;
    cam_snapshot_t camera_status;
    cam_pixels_t *camera_pixels;
    lv_obj_t *camera_preview_image;
    uint32_t camera_preview_number;
    bool camera_available;
    unsigned camera_request;
    unsigned camera_power_request;
    uint32_t camera_wait_at;
    uint32_t camera_last_completed, camera_flash_until, camera_photo_until;
    bool camera_zoom, camera_delete_confirm;
    unsigned wifi_portal_generation;
    uint32_t camera_last_flash;
    lv_point_t camera_swipe_start;
    lv_image_dsc_t camera_images[CAM_MAX+2];
    lv_obj_t *settings_list;
    lv_obj_t *camera_scroll;
    bool microphone_available;
    mic_snapshot_t microphone_status;
    unsigned microphone_source, microphone_boost, microphone_filter, microphone_selected;
    unsigned microphone_request, microphone_power_request;
    uint32_t microphone_wait_at;
} radio_view_t;
void radio_view_init(radio_view_t *view, app_runtime_t *application,
                     const radio_catalog_t *catalog);
void radio_view_input(void *context, input_action_t action, int value, uint32_t now);
void radio_view_refresh(radio_view_t *view);
bool radio_view_destroy(radio_view_t *view);
void radio_view_network_state(radio_view_t *view,const cellular_state_t *cellular,
                              const wifi_state_t *wifi,const bt_state_t *bluetooth);
bool radio_view_camera_state(radio_view_t *view,const cam_snapshot_t *status,
                             const cam_pixels_t *pixels,uint32_t preview_number);
#endif
