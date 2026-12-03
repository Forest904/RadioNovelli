#ifndef RADIO_APPLICATION_RUNTIME_H
#define RADIO_APPLICATION_RUNTIME_H
#include "core/system_contract.h"

#include "core/controls.h"
#include "core/resources.h"
#include "core/bluetooth.h"
#include "core/media_commands.h"
#include "core/wifi.h"
#include "core/cellular.h"
#include "application/coordinator.h"
#include "core/time_policy.h"
#include "application/browser_session.h"

enum { APP_TRANSPORT_CAPACITY=64 };
typedef struct {
    uint64_t revision;
    bool running,complete,failed,cache_loaded,cache_error;
} app_scan_snapshot_t;
typedef struct {
    bool browser_open,camera_pending,camera_busy,microphone_busy;
    bool player_lease_waiting,player_owned,player_transitioning;
    bool scan_enabled,scan_running,scan_complete,scan_failed;
    bool cache_writer_running,cache_pending;
} app_scan_inputs_t;
typedef struct { bool cancel,reset,start; } app_scan_plan_t;
typedef struct { bool expired,ready; } app_capture_plan_t;
typedef enum { APP_TRANSPORT_MEDIA, APP_TRANSPORT_SCAN, APP_TRANSPORT_CANCEL,
               APP_TRANSPORT_BLUETOOTH, APP_TRANSPORT_WIFI,
               APP_TRANSPORT_CELLULAR, APP_TRANSPORT_CAMERA,
               APP_TRANSPORT_MICROPHONE } app_transport_kind_t;
typedef struct {
    app_transport_kind_t kind;
    void *context;
    union {
        bool (*media)(void *,cd_command_t);
        void (*signal)(void *);
        bool (*bluetooth)(void *,bt_action_t,const char *);
        bool (*wifi)(void *,wifi_action_t,const wifi_network_t *,const char *);
        bool (*cellular)(void *,cellular_action_t,const char *);
        bool (*camera)(void *,unsigned,unsigned);
        bool (*microphone)(void *);
    } dispatch;
    unsigned action,item;
    uint64_t id,generation;
    char path[128];
    wifi_network_t network;
    bool has_network,has_text;
    char text[WIFI_SECRET_SIZE];
} app_transport_t;

/* The composition root owns these objects during the R03 migration. This
 * application step is shared by Linux and the simulator. The player port can
 * still call an adapter on this thread; R03 must move that work to a runner. */
typedef struct {
    player_t *player;
    controls_t *controls;
    resource_arbiter_t *resources;
    app_coordinator_t coordinator;
    app_transport_t transports[APP_TRANSPORT_CAPACITY];
    unsigned transport_head,transport_count,transport_high_water;
    uint64_t stop_id,stop_generation;
    bool stop_pending;
    app_transport_t after_stop;
    bool after_stop_pending;
    struct {
        void *context;
        app_snapshot_t (*observe)(void *,uint32_t);
    } external[APP_EXTERNAL_COUNT];
    struct {
        void *context;
        bool (*submit)(void *,app_command_kind_t,unsigned,const char *);
        time_status_t (*snapshot)(void *);
        time_status_t observed;
    } time;
    browser_session_t *browser;
    bool browser_audio_requested;
    bt_port_t bluetooth;
    struct {
        void *context;
        bool (*command)(void *,unsigned,unsigned);
    } camera;
    struct {
        void *refresh_context,*cancel_context;
        bool (*refresh)(void *);
        void (*cancel)(void *);
    } microphone;
    uint32_t shutdown_notice_at;
    bool shutdown_notice_armed;
    system_snapshot_t system;
    uint64_t scan_generation,scan_token;
    bool scan_rescan_requested;
    bool scan_cancel_requested;
    unsigned scan_mode;
    uint64_t dab_revision;
    bool dab_verified,dab_cache_error;
    app_scan_snapshot_t scan_observed;
    uint64_t capture_token[2],capture_generation[2];
    uint64_t writer_token[2],writer_generation[2];
} app_runtime_t;

typedef struct {
    bool audio_ready;
    bool stop_browser;
    bool audio_requested;
} app_browser_decision_t;

typedef struct {
    bool dab_legacy_unverified;
    uint64_t dab_revision;
    bool web_network_busy;
} app_play_guard_t;
typedef enum { APP_SAVE_UNCHANGED, APP_SAVE_DIRTY, APP_SAVE_RUNNING,
               APP_SAVE_CONFIRMED, APP_SAVE_UNCONFIRMED } app_save_state_t;
typedef struct {
    bool touch,controls,audio,wifi,bluetooth,storage,backlight,camera;
} app_cleanup_report_t;

void app_runtime_init(app_runtime_t *runtime, player_t *player,
                      controls_t *controls, resource_arbiter_t *resources);
void app_runtime_step(app_runtime_t *runtime, uint32_t now_ms);
bool app_runtime_play(app_runtime_t *runtime,radio_source_t source,unsigned item,
                      uint32_t now_ms,app_play_guard_t guard);
void app_runtime_stop(app_runtime_t *runtime,uint32_t now_ms);
void app_runtime_control(app_runtime_t *runtime,input_action_t action,int value,
                         uint32_t now_ms);
/* Trusted backend sample only; disabled until an explicit calibrated policy exists. */
bool app_runtime_battery(app_runtime_t *,battery_guard_t *,const battery_policy_t *,
                         const energy_sample_t *,uint64_t now_ms);
void app_runtime_wake(app_runtime_t *runtime);
bool app_runtime_wake_if_ready(app_runtime_t *runtime,bool requested,bool scan_running);
void app_runtime_display_wake_control(app_runtime_t *runtime,input_action_t action,uint32_t now);
bool app_runtime_display_should_dim(const app_runtime_t *runtime,bool already_dimmed,
                                    bool camera_pending,bool camera_busy,bool microphone_busy,
                                    unsigned timeout_seconds,uint32_t now_ms,
                                    uint32_t last_activity_ms);
bool app_runtime_shutdown_notice_due(const app_runtime_t *runtime,uint32_t now_ms);
bool app_runtime_capture_expired(const app_runtime_t *runtime,uint32_t now_ms,
                                 uint32_t requested_at_ms,bool scan_failed_release);
app_capture_plan_t app_runtime_capture_plan(const app_runtime_t *runtime,
    uint32_t now_ms,uint32_t requested_at_ms,bool scan_running,
    bool scan_failed_release,bool other_capture_busy,bool other_safe);
void app_runtime_bind_external(app_runtime_t *runtime,app_external_kind_t kind,
                               void *context,app_snapshot_t (*observe)(void *,uint32_t));
bool app_runtime_resource_active(const app_runtime_t *runtime,resource_service_t service);
bool app_runtime_scan_acquire(app_runtime_t *runtime);
void app_runtime_scan_rescan(app_runtime_t *runtime,uint32_t now_ms);
void app_runtime_dab_refresh(app_runtime_t *runtime,uint32_t now_ms,bool rebuild);
bool app_runtime_scan_rescan_pending(const app_runtime_t *runtime);
void app_runtime_scan_rescan_ack(app_runtime_t *runtime);
bool app_runtime_scan_observe(app_runtime_t *runtime,bool running,bool complete,
                              bool failed,bool cache_loaded,bool cache_error);
app_scan_snapshot_t app_runtime_scan_snapshot(const app_runtime_t *runtime);
app_scan_plan_t app_runtime_scan_plan(const app_runtime_t *runtime,app_scan_inputs_t input);
void app_runtime_scan_finished(app_runtime_t *runtime,bool release_confirmed);
uint64_t app_runtime_scan_token(const app_runtime_t *runtime);
uint64_t app_runtime_capture_request(app_runtime_t *runtime,resource_service_t service,
                                     uint64_t generation);
uint64_t app_runtime_capture_token(const app_runtime_t *runtime,resource_service_t service);
void app_runtime_capture_release(app_runtime_t *runtime,resource_service_t service,
                                 bool release_confirmed);
void app_runtime_capture_cancel_pending(app_runtime_t *runtime,resource_service_t service);
uint64_t app_runtime_writer_request(app_runtime_t *runtime,resource_service_t service,
                                    uint64_t generation);
uint64_t app_runtime_final_preferences_request(app_runtime_t *runtime,
                                               uint64_t generation);
void app_runtime_writer_finished(app_runtime_t *runtime,resource_service_t service,
                                 bool commit_confirmed);
void app_runtime_writer_cancel_pending(app_runtime_t *runtime,resource_service_t service);
app_save_state_t app_runtime_save_feedback(const app_runtime_t *runtime,
    bool writer_running,bool writer_blocked,bool running_matches_current,
    bool current_differs_from_committed,bool saved_once);
bool app_runtime_storage_confirmed(const app_runtime_t *runtime,bool preferences_blocked);
bool app_runtime_shutdown_confirmed(const app_runtime_t *runtime,
                                    app_cleanup_report_t report);
void app_runtime_bind_time(app_runtime_t *runtime,void *context,
                           bool (*submit)(void *,app_command_kind_t,unsigned,const char *),
                           time_status_t (*snapshot)(void *));
bool app_runtime_time(app_runtime_t *runtime,app_command_kind_t kind,unsigned value,
                      const char *text);
time_status_t app_runtime_time_snapshot(const app_runtime_t *runtime);
bool app_runtime_time_available(const app_runtime_t *runtime);
void app_runtime_bind_browser(app_runtime_t *runtime,browser_session_t *session);
bool app_runtime_browser_create(app_runtime_t *runtime);
bool app_runtime_browser_destroy(app_runtime_t *runtime);
bool app_runtime_browser_command(app_runtime_t *runtime,const char *json);
bool app_runtime_browser_text(app_runtime_t *runtime,const char *operation,const char *text);
bool app_runtime_browser_open(app_runtime_t *runtime,bool audio_safe,bool closing,
                              bool already_requested,bool failed);
bool app_runtime_youtube_open(app_runtime_t *runtime);
bool app_runtime_browser_wait_failed(bool visible,bool audio_safe,bool closing,
                                     bool active,bool start_requested,uint32_t now_ms,
                                     uint32_t opened_at_ms);
void app_runtime_browser_stop(app_runtime_t *runtime,uint32_t now_ms);
browser_snapshot_t app_runtime_browser_snapshot(app_runtime_t *runtime,uint32_t now_ms);
bool app_runtime_browser_frame_presented(app_runtime_t *runtime);
void app_runtime_browser_frame_retired(app_runtime_t *runtime);
bool app_runtime_youtube_frame(app_runtime_t *,uint32_t attempt,browser_snapshot_t *);
void app_runtime_youtube_release_frame(app_runtime_t *,bool detach);
bool app_runtime_browser_reset(app_runtime_t *runtime);
app_browser_decision_t app_runtime_browser_audio_step(app_runtime_t *runtime,
    bool enabled,bool resources_safe,bool closing,bool failed,bool active,bool youtube,uint32_t now_ms);
void app_runtime_browser_audio_reset(app_runtime_t *runtime);
bool app_runtime_media(app_runtime_t *runtime,void *context,
                       bool (*command)(void *,cd_command_t),cd_command_t action);
bool app_runtime_media_after_stop(app_runtime_t *runtime,void *context,
                                  bool (*command)(void *,cd_command_t),cd_command_t action,
                                  uint32_t now_ms);
bool app_runtime_signal(app_runtime_t *runtime,void *context,
                        void (*command)(void *),bool cancel);
void app_runtime_bind_bluetooth(app_runtime_t *runtime,bt_port_t port);
bool app_runtime_bluetooth_available(const app_runtime_t *runtime);
bool app_runtime_bluetooth(app_runtime_t *runtime,bt_action_t action,const char *path);
bool app_runtime_bluetooth_target(const bt_state_t *state,bool preferred_locked,
                                  const char preferred[18],char address[18]);
bool app_runtime_wifi(app_runtime_t *runtime,wifi_port_t port,wifi_action_t action,
                      const wifi_network_t *network,const char *text);
bool app_runtime_cellular(app_runtime_t *runtime,cellular_port_t port,
                          cellular_action_t action,const char *text);
bool app_runtime_cellular_after_stop(app_runtime_t *runtime,cellular_port_t port,
                                     cellular_action_t action,uint32_t now_ms);
bool app_runtime_cellular_pending(const app_runtime_t *runtime);
void app_runtime_bind_camera(app_runtime_t *runtime,void *context,
                             bool (*command)(void *,unsigned,unsigned));
bool app_runtime_camera(app_runtime_t *runtime,unsigned action,unsigned item);
void app_runtime_bind_microphone(app_runtime_t *runtime,void *refresh_context,
    bool (*refresh)(void *),void *cancel_context,void (*cancel)(void *));
bool app_runtime_microphone_refresh(app_runtime_t *runtime);
void app_runtime_microphone_cancel(app_runtime_t *runtime);

#endif
