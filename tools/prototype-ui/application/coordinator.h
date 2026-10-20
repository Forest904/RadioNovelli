#ifndef RADIO_APPLICATION_COORDINATOR_H
#define RADIO_APPLICATION_COORDINATOR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { APP_COMMAND_CAPACITY = 64, APP_EVENT_CAPACITY = 64 };

/* Single-owner, deterministic contract. The runner serializes UI producers
 * and service completions before calling these functions. */

typedef enum {
    APP_PLAY, APP_SCAN, APP_CAMERA, APP_MICROPHONE, APP_NETWORK,
    APP_BROWSER, APP_PREFERENCES, APP_VOLUME, APP_BRIGHTNESS,
    APP_TIME_READ, APP_TIME_SET, APP_TIME_ATTEST, APP_TIME_NETWORK,
    APP_TIME_ZONE, APP_TIME_FINISH,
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
} app_snapshot_t;
typedef struct {
    app_command_t commands[APP_COMMAND_CAPACITY];
    app_event_t events[APP_EVENT_CAPACITY];
    unsigned command_head, command_count, event_head, event_count;
    uint64_t next_id;
    app_snapshot_t state;
    app_command_kind_t priority_kind;
    uint64_t priority_generation;
} app_coordinator_t;

void app_coordinator_init(app_coordinator_t *app);
app_submit_result_t app_submit(app_coordinator_t *app, app_command_kind_t kind,
                               int32_t value, unsigned item, uint64_t *id);
app_submit_result_t app_submit_text(app_coordinator_t *app,app_command_kind_t kind,
                                    const char *value,uint64_t *id);
bool app_take_command(app_coordinator_t *app, app_command_t *command);
bool app_post_event(app_coordinator_t *app, app_event_t event);
void app_step(app_coordinator_t *app, uint64_t now_ms);
app_snapshot_t app_snapshot(const app_coordinator_t *app);

#endif
