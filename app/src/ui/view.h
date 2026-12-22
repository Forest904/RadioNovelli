#ifndef RADIO_VIEW_H
#define RADIO_VIEW_H
#include "src/application/updates/update_status.h"
#include "src/core/audio/equalizer.h"
#include "src/core/preferences/personal.h"
#include "src/core/player/player.h"
#include "src/core/player/catalog.h"
#include "src/core/system/controls.h"
#include "lvgl.h"
#include "src/ui/widgets/form.h"
#include "src/ui/widgets/station_carousel.h"
#include "src/core/connectivity/wifi.h"
#include "src/core/connectivity/cellular.h"
#include "src/core/connectivity/bluetooth.h"
#include "src/services/catalogs/web_catalog.h"
#include "src/services/catalogs/sd_catalog_snapshot.h"
#include "src/core/player/media_commands.h"
#include "src/core/player/media_snapshots.h"
#include "src/core/system/time_policy.h"
#include "src/services/radio/fm_rds.h"
#include "components/camera/camera.h"
#include "components/microphone/microphone.h"
#include "components/browser/view.h"
#include "src/application/runtime.h"
typedef enum { PAGE_HOME, PAGE_RADIO, PAGE_MUSIC, PAGE_SETTINGS, PAGE_DETAIL,
    PAGE_CAMERA, PAGE_GALLERY, PAGE_PHOTO, PAGE_CAMERA_DETAILS, PAGE_MICROPHONE, PAGE_BROWSER } ui_page_t;
typedef app_save_state_t ui_save_state_t;
#define UI_SAVE_UNCHANGED APP_SAVE_UNCHANGED
#define UI_SAVE_DIRTY APP_SAVE_DIRTY
#define UI_SAVE_RUNNING APP_SAVE_RUNNING
#define UI_SAVE_CONFIRMED APP_SAVE_CONFIRMED
#define UI_SAVE_UNCONFIRMED APP_SAVE_UNCONFIRMED
typedef struct radio_view radio_view_t;
struct radio_view {
    app_player_snapshot_t player;
    app_runtime_t *application;
    browser_view_t browser;
    bool browser_resources_safe, browser_audio_enabled, browser_audio_requested;
    controls_t controls;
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
    unsigned preset_selection;
    int32_t preset_scroll;
    lv_obj_t *preset_list;
    bool presets_edit,legacy_presets,eq_comparing;
    eq_state_t eq_state;
    const char *favorite_notice, *preset_notice;
    eq_preferences_t eq;
    eq_output_t eq_profile;
    bool tuner_pcm_active,manual_jack,bt_ready,sensed_jack,jack_detect;
    lv_obj_t *eq_sliders[EQ_BANDS], *eq_labels[EQ_BANDS];
    unsigned brightness, timeout_seconds;
    ui_save_state_t save_state;
    unsigned timezone;
    time_status_t time_status;
    bool time_busy,time_failed;
    bool cellular_requested;
    char cellular_notice[160];
    cellular_state_t cellular;
    bool cellular_available;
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
    const web_catalog_t *web;
    station_carousel_t station_carousel;
    radio_source_t carousel_source;
    uint16_t station_order[WEB_MAX_STATIONS];
    uint8_t favorite_by_index[WEB_MAX_STATIONS];
    int32_t station_scroll[RADIO_WEB+1];
    bool station_reveal[RADIO_WEB+1];
    lv_obj_t *clock_label;
    char clock[6];
    bool fm_manual;
    const char *app_version;
    update_status_t update;
    char music_result[512],music_query[256];
    char artist_card[512];
    ui_page_t artist_origin;
    ui_page_t browser_return;
    cd_snapshot_t cd_status;
    lv_obj_t *cd_list;
    int32_t cd_scroll;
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
    ui_form_t form;
    lv_obj_t *fm_slider_label,*fm_slider;
    lv_obj_t *display_slider_label;
    cam_snapshot_t camera_status;
    cam_pixels_t *camera_pixels;
    lv_obj_t *camera_preview_image;
    uint32_t camera_preview_number;
    bool camera_available;
    bool camera_waiting;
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
    bool microphone_waiting;
};
void radio_view_prepare_web_catalog_change(radio_view_t *view);
void radio_view_init(radio_view_t *view, app_runtime_t *application,
                     const radio_catalog_t *catalog);
void radio_view_input(void *context, input_action_t action, int value, uint32_t now);
void radio_view_refresh(radio_view_t *view);
void radio_view_publish_navigation(radio_view_t *view);
app_browser_environment_t radio_view_browser_environment(const radio_view_t *);
bool radio_view_destroy(radio_view_t *view);
void radio_view_network_state(radio_view_t *view,const cellular_state_t *cellular,
                              const wifi_state_t *wifi,const bt_state_t *bluetooth);
void radio_view_microphone_state(radio_view_t *,mic_snapshot_t);
bool radio_view_camera_state(radio_view_t *view,const cam_snapshot_t *status,
                             const cam_pixels_t *pixels,uint32_t preview_number);
#endif
