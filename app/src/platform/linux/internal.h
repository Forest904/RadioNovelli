#ifndef RADIO_LINUX_INTERNAL_H
#define RADIO_LINUX_INTERNAL_H
#define _POSIX_C_SOURCE 200809L
#include "components/browser/audio.h"
#include "src/platform/linux/linux_display.h"
#include "src/platform/linux/linux_touch.h"
#include "src/platform/linux/linux_controls.h"
#include "src/services/simulation/mock_audio.h"
#include "src/services/simulation/mock_catalog.h"
#include "src/platform/audio/linux_audio.h"
#include "src/platform/tuner/tuner_lease_trace.h"
#include "src/platform/tuner/dab_catalog.h"
#include "src/platform/audio/web_audio.h"
#include "src/platform/media/cd_audio.h"
#include "src/platform/media/sd_audio.h"
#include "src/platform/media/local_video.h"
#include "src/services/media/web_decode.h"
#include "src/services/media/sd_decode.h"
#include "src/platform/tuner/fm_scan.h"
#include "src/platform/tuner/fm_catalog_runner.h"
#include "src/platform/connectivity/linux_wifi.h"
#include "src/platform/connectivity/linux_bluetooth.h"
#include "src/platform/audio/bt_output.h"
#include "src/platform/linux/board_port.h"
#include "src/platform/workers/bounded_command.h"
#include "src/ui/view.h"
#include "src/ui/screens/microphone_view.h"
#include "components/camera/client.h"
#include "src/ui/input/touch_probe.h"
#include "src/platform/workers/time_status.h"
#include "src/platform/workers/time_runner.h"
#include "src/platform/connectivity/network_runner.h"
#include "src/platform/connected/connected_runner.h"
#include "src/platform/storage/persistent_state.h"
#include "src/platform/storage/station_cache.h"
#include "src/platform/storage/preferences_writer.h"
#include "src/platform/audio/eq_settings.h"
#include "src/platform/audio/jack_input.h"
#include "src/platform/tuner/tuner_pcm.h"
#include "src/platform/storage/preferences_runner.h"
#include "src/platform/storage/personal_runner.h"
#include "src/platform/workers/capture_runner.h"
#include "src/platform/workers/shutdown_runner.h"
#include "src/platform/workers/shutdown_worker.h"
#include "src/platform/connectivity/bluetooth_runner.h"
#include "device_identity.h"
#include "src/platform/connectivity/cellular_linux.h"
#include "src/core/resources/resources.h"
#include "src/application/runtime.h"
#include "src/platform/workers/app_runner.h"
#include "src/platform/audio/async_audio.h"
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "src/platform/linux/backlight.h"
#include <fcntl.h>
#include <unistd.h>

typedef struct {
    radio_view_t *view;
    linux_touch_t *touch;
    backlight_t backlight;
    uint32_t last_activity;
    bool dimmed, wake_pending;
    app_runner_t *brightness_runner;
    mic_service_t *microphone;
} display_policy_t;

typedef struct {
    resource_arbiter_t *resources;
    sd_catalog_t *catalog;
    sd_audio_t *audio;
    uint64_t token,generation;
    uint32_t start_revision;
    bool pending;
} sd_gate_t;

typedef struct {
    resource_arbiter_t *resources;
    network_runner_t *runner;
    uint64_t token,generation;
} network_gate_t;

typedef struct {
    app_runtime_t *application;
    shutdown_runner_t *shutdown_runner;
    shutdown_worker_t browser_ui_worker,player_ui_worker;
    shutdown_worker_t services_worker,audio_worker,network_worker,camera_worker,storage_worker;
    bool network_safe,cellular_safe,sd_catalog_safe,time_safe;
    bool services_ui_done,audio_ui_done,player_unsafe,scanner_hardware_safe,microphone_safe;
    bool microphone_reaped,camera_hardware_safe;
    radio_view_t *view;
    controls_t *controls;
    player_t *player;
    resource_arbiter_t *resources;
    linux_touch_t *touch;
    linux_display_t *display;
    linux_controls_t *keys;
    touch_probe_t *probe;
    fm_catalog_runner_t *fm_runner;
    microphone_archive_runner_t *microphone_archive;
    camera_archive_runner_t *archive_gate;
    bluetooth_runner_t *bluetooth_runner;
    app_runner_t *brightness_runner;
    time_runner_t *time_runner;
    async_audio_t *audio_executor;
    sd_audio_t *sd_audio;
    sd_catalog_t *sd_catalog;
    sd_gate_t *sd_gate;
    cd_audio_t *cd_audio;
    network_runner_t *network_runner;
    connected_runner_t *connected;
    connected_catalog_t *connected_catalog;
    network_gate_t *network_gate;
    cellular_linux_t *cellular;
    preferences_runner_t *preferences_runner;
    personal_runner_t *personal_runner;
    web_catalog_t *web;
    mic_service_t *microphone;
    camera_client_t *camera;
    bool probing,fm_real,persistent,brightness_started,time_started,network_started;
    bool browser_failed,bluetooth_failed,controls_failed,audio_failed,wifi_failed;
    bool camera_failed,camera_final,storage_failed;
} linux_shutdown_state_t;

extern display_policy_t display_policy;
extern atomic_bool backlight_failed;
bool linux_cd_view_command(void *context,cd_command_t command);
cd_snapshot_t linux_cd_view_snapshot(void *context);
bool linux_cd_view_snapshot_try(void *context,cd_snapshot_t *snapshot);
void linux_sd_gate_scan(void *context);
void linux_sd_gate_cancel(void *context);
bool linux_sd_gate_command(void *context,cd_command_t command);
app_snapshot_t linux_network_operation(void *context,uint32_t now_ms);
void linux_microphone_cancel_intent(void *context);
sd_play_snapshot_t linux_sd_gate_snapshot(void *context);
bool linux_sd_gate_snapshot_try(void *context,sd_play_snapshot_t *snapshot);
void linux_sd_gate_poll(sd_gate_t *gate);
bool linux_network_gate_begin(network_gate_t *gate);
void linux_network_gate_poll(network_gate_t *gate);
bool linux_network_gate_wifi(void *context,wifi_action_t action,const wifi_network_t *network,const char *secret);
bool linux_network_gate_cell(void *context,cellular_action_t action,const char *value);
bool linux_runtime_time_submit(void *context,app_command_kind_t kind,unsigned value,
                                const char *text);
time_status_t linux_runtime_time_snapshot(void *context);
shutdown_result_t linux_shutdown_poll(void *context,shutdown_phase_t phase,bool first);
uint64_t linux_shutdown_clock(void *context);
bool linux_emergency_audio_safe(void);
bool linux_display_backlight_set(display_policy_t *d,unsigned percent);
uint32_t linux_tick(void);
app_event_kind_t linux_brightness_dispatch(void *context,const app_command_t *command,
                                            uint64_t *token);
bool linux_audio_controls_dispatch(void *context,unsigned volume,bool muted);
bool linux_backlight_request(display_policy_t *d,unsigned percent);
void linux_display_change(void *context,unsigned brightness,unsigned timeout_seconds);
void linux_touch_activity(void *context);
void linux_probe_report(const char *event, int value);
void linux_control_action(void *context, input_action_t action, int value, uint32_t now);
#endif
