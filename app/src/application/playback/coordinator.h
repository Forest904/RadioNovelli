#ifndef RADIO_APPLICATION_COORDINATOR_H
#define RADIO_APPLICATION_COORDINATOR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "src/application/diagnostics/diagnostics.h"

enum { APP_COMMAND_CAPACITY = 64, APP_EVENT_CAPACITY = 64 };

/* Single-owner, deterministic contract. The runner serializes UI producers
 * and service completions before calling these functions. */

typedef enum {
    APP_PLAY, APP_SCAN, APP_CAMERA, APP_MICROPHONE, APP_NETWORK,
    APP_BROWSER, APP_PREFERENCES, APP_VOLUME, APP_BRIGHTNESS,
    APP_TIME_READ, APP_TIME_SET, APP_TIME_ATTEST, APP_TIME_NETWORK,
    APP_TIME_ZONE, APP_TIME_FINISH,
    APP_MEDIA, APP_BLUETOOTH,
    APP_STOP, APP_CANCEL, APP_SHUTDOWN, APP_COMMAND_COUNT
} app_command_kind_t;
typedef enum {
    APP_ACCEPTED, APP_BUSY, APP_INVALID, APP_STOPPING
} app_submit_result_t;
typedef enum {
    APP_EVENT_STARTED, APP_EVENT_OBSERVED, APP_EVENT_FAILED,
    APP_EVENT_RELEASED, APP_EVENT_COMMITTED, APP_EVENT_UNCERTAIN
} app_event_kind_t;
typedef enum {
    APP_IDLE, APP_PENDING, APP_RUNNING, APP_FAILED, APP_UNCERTAIN
} app_observed_t;
typedef struct {
    app_command_kind_t kind;
    uint64_t id, generation;
    int32_t value;
    unsigned item;
    char text[32];
} app_command_t;
typedef struct {
    app_event_kind_t kind;
    app_command_kind_t command;
    uint64_t id, generation, lease_token;
} app_event_t;
typedef enum { APP_EXTERNAL_BROWSER, APP_EXTERNAL_NETWORK,
               APP_EXTERNAL_COUNT } app_external_kind_t;
typedef struct {
    uint64_t revision,id,generation;
    app_command_kind_t desired;
    app_observed_t observed;
    bool pending,stopping;
} app_external_state_t;
typedef struct {
    uint64_t revision, generation;
    app_command_kind_t desired;
    app_observed_t observed;
    uint64_t request_id;
    bool can_start, stopping, shutdown;
    unsigned pending_commands, pending_events;
    unsigned command_high_water, event_high_water;
    uint64_t released_token;
    app_observed_t preferences;
    uint64_t preferences_id, preferences_generation;
    app_external_state_t external[APP_EXTERNAL_COUNT];
} app_snapshot_t;
typedef struct {
    app_command_t commands[APP_COMMAND_CAPACITY];
    app_event_t events[APP_EVENT_CAPACITY];
    unsigned command_head, command_count, event_head, event_count;
    unsigned tracked_depth;
    uint64_t next_id;
    app_snapshot_t state;
    app_command_kind_t priority_kind;
    uint64_t priority_generation;
    radio_diagnostics_t *diagnostics;
} app_coordinator_t;
void app_coordinator_diagnostics(app_coordinator_t *,radio_diagnostics_t *);

void app_coordinator_init(app_coordinator_t *app);
app_submit_result_t app_submit(app_coordinator_t *app, app_command_kind_t kind,
                               int32_t value, unsigned item, uint64_t *id);
app_submit_result_t app_submit_text(app_coordinator_t *app,app_command_kind_t kind,
                                    const char *value,uint64_t *id);
/* Track an operation whose complete payload is queued by its owner. */
bool app_track_request(app_coordinator_t *,app_command_kind_t,uint64_t *id,uint64_t *generation);
void app_track_depth(app_coordinator_t *,unsigned pending);
bool app_take_command(app_coordinator_t *app, app_command_t *command);
bool app_post_event(app_coordinator_t *app, app_event_t event);
void app_step(app_coordinator_t *app, uint64_t now_ms);
app_snapshot_t app_snapshot(const app_coordinator_t *app);
void app_observe_external(app_coordinator_t *app,app_external_kind_t kind,
                          app_snapshot_t observed);

/* Pure gates shared by input paths and the Linux composition root. Callers
 * retain the R02 lease; these decisions never grant or release resources. */
bool app_wake_ready(bool requested,bool player_owned,bool scan_running,
                    bool player_stopping,bool player_fault);
bool app_browser_safe(bool scan_owned,bool camera_owned,bool mic_owned,
                      bool camera_safe,bool mic_safe);
bool app_capture_ready(bool player_owned,bool player_queued,bool player_stopping,
                       bool scan_running,bool other_capture_busy,bool other_safe);
bool app_scan_cancel_needed(bool awake,bool browser_open,bool camera_pending,
                            bool camera_busy,bool microphone_busy,bool player_lease_waiting);
bool app_scan_start_ready(bool awake,bool scan_requested,bool scan_running,
                          bool scan_complete,bool scan_failed,bool browser_open,
                          bool camera_pending,bool camera_busy,bool microphone_busy,
                          bool player_owned,bool player_transitioning);
bool app_network_stop_needed(bool awake,bool player_owned,bool cellular_running,
                             bool cellular_owned,bool cellular_fault);
bool app_cd_refresh_due(bool cd_visible,bool cd_absent,uint32_t now_ms,
                        uint32_t previous_ms);
bool app_preferences_due(bool changed,bool writer_running,bool writer_blocked,
                         bool cache_pending,uint32_t now_ms,uint32_t changed_at_ms);
bool app_browser_audio_request(bool enabled,bool close_requested,bool requested,
                               bool resources_safe,bool player_stopped,
                               bool player_owned,bool player_queued);
bool app_browser_audio_ready(bool enabled,bool browser_owned,bool player_playing,
                             bool player_stopped,bool player_owned,bool player_queued);
bool app_browser_audio_stop(bool enabled,bool requested,bool browser_owned,
                            bool player_error,bool player_stopped,bool player_stopping);

#endif
