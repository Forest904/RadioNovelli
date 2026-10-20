#ifndef RADIO_APPLICATION_RUNTIME_H
#define RADIO_APPLICATION_RUNTIME_H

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
} app_runtime_t;

typedef struct {
    bool audio_ready;
    bool stop_browser;
    bool audio_requested;
} app_browser_decision_t;

typedef struct {
    bool dab_legacy_unverified;
    bool web_network_busy;
} app_play_guard_t;

void app_runtime_init(app_runtime_t *runtime, player_t *player,
                      controls_t *controls, resource_arbiter_t *resources);
void app_runtime_step(app_runtime_t *runtime, uint32_t now_ms);
bool app_runtime_play(app_runtime_t *runtime,radio_source_t source,unsigned item,
                      uint32_t now_ms,app_play_guard_t guard);
void app_runtime_stop(app_runtime_t *runtime,uint32_t now_ms);
void app_runtime_control(app_runtime_t *runtime,input_action_t action,int value,
                         uint32_t now_ms);
void app_runtime_wake(app_runtime_t *runtime);
bool app_runtime_wake_if_ready(app_runtime_t *runtime,bool requested,bool scan_running);
bool app_runtime_display_should_dim(const app_runtime_t *runtime,bool already_dimmed,
                                    bool camera_pending,bool camera_busy,bool microphone_busy,
                                    unsigned timeout_seconds,uint32_t now_ms,
                                    uint32_t last_activity_ms);
bool app_runtime_shutdown_notice_due(const app_runtime_t *runtime,uint32_t now_ms,
                                     uint32_t notice_started_ms);
bool app_runtime_capture_expired(const app_runtime_t *runtime,uint32_t now_ms,
                                 uint32_t requested_at_ms,bool scan_failed_release);
void app_runtime_bind_external(app_runtime_t *runtime,app_external_kind_t kind,
                               void *context,app_snapshot_t (*observe)(void *,uint32_t));
bool app_runtime_resource_active(const app_runtime_t *runtime,resource_service_t service);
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
bool app_runtime_browser_wait_failed(bool visible,bool audio_safe,bool closing,
                                     bool active,bool start_requested,uint32_t now_ms,
                                     uint32_t opened_at_ms);
void app_runtime_browser_stop(app_runtime_t *runtime,uint32_t now_ms);
browser_snapshot_t app_runtime_browser_snapshot(app_runtime_t *runtime,uint32_t now_ms);
bool app_runtime_browser_frame_presented(app_runtime_t *runtime);
void app_runtime_browser_frame_retired(app_runtime_t *runtime);
bool app_runtime_browser_reset(app_runtime_t *runtime);
app_browser_decision_t app_runtime_browser_audio_step(app_runtime_t *runtime,
    bool enabled,bool resources_safe,bool closing,bool failed,bool active,uint32_t now_ms);
void app_runtime_browser_audio_reset(app_runtime_t *runtime);
bool app_runtime_media(app_runtime_t *runtime,void *context,
                       bool (*command)(void *,cd_command_t),cd_command_t action);
bool app_runtime_media_after_stop(app_runtime_t *runtime,void *context,
                                  bool (*command)(void *,cd_command_t),cd_command_t action,
                                  uint32_t now_ms);
bool app_runtime_signal(app_runtime_t *runtime,void *context,
                        void (*command)(void *),bool cancel);
bool app_runtime_bluetooth(app_runtime_t *runtime,bt_port_t port,
                            bt_action_t action,const char *path);
bool app_runtime_wifi(app_runtime_t *runtime,wifi_port_t port,wifi_action_t action,
                      const wifi_network_t *network,const char *text);
bool app_runtime_cellular(app_runtime_t *runtime,cellular_port_t port,
                          cellular_action_t action,const char *text);
bool app_runtime_cellular_after_stop(app_runtime_t *runtime,cellular_port_t port,
                                     cellular_action_t action,uint32_t now_ms);
bool app_runtime_cellular_pending(const app_runtime_t *runtime);
bool app_runtime_camera(app_runtime_t *runtime,void *context,
                        bool (*command)(void *,unsigned,unsigned),
                        unsigned action,unsigned item);
bool app_runtime_microphone(app_runtime_t *runtime,void *context,
                            bool (*command)(void *));
void app_runtime_microphone_cancel(app_runtime_t *runtime,void *context,
                                   void (*cancel)(void *));

#endif
