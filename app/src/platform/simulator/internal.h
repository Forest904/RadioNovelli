#ifndef RADIO_SIMULATOR_INTERNAL_H
#define RADIO_SIMULATOR_INTERNAL_H
#include "src/core/player/player.h"
#include "src/application/runtime.h"
#include "src/core/player/fm_request.h"
#include "src/services/simulation/mock_audio.h"
#include "src/services/simulation/mock_catalog.h"
#include "src/services/simulation/mock_bluetooth.h"
#include "src/services/catalogs/sd_catalog.h"
#include "src/services/connected/connected_client.h"
#include "src/services/connected/support_report.h"
#include "src/platform/connectivity/bluetooth_worker.h"
#include "components/camera/client.h"
#include "src/ui/view.h"
#include "src/ui/widgets/carousel.h"
#include "src/platform/simulator/sdl_controls.h"
#include "src/platform/connectivity/network_runner.h"
#include "lvgl.h"
#include <SDL.h>
#include <stdatomic.h>
#include <signal.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/resource.h>

typedef struct {
    lv_display_t *display;
    SDL_Renderer *renderer;
    uint32_t window_id;
    mock_audio_t mock;
    player_t player;
    resource_arbiter_t resources;
    controls_t controls;
    app_runtime_t application;
    input_t input;
    sdl_controls_t keys;
    radio_view_t view;
    web_catalog_t web;
    bluetooth_t bluetooth;
    mock_bluetooth_t bluetooth_mock;
    bool bluetooth_started;
    bool r06_measuring;
    uint64_t r06_step_us[2048];
    unsigned r06_steps;
    uint64_t r06_step_max_us;
} simulator_t;

extern atomic_bool quit_requested;
uint64_t simulator_monotonic_us(void);
uint64_t simulator_process_write_bytes(void);
int simulator_event_filter(void *context, SDL_Event *event);
void simulator_step(simulator_t *sim);
void simulator_pump(simulator_t *sim, uint32_t milliseconds);
bool simulator_capture(simulator_t *sim, const char *directory, const char *name);
void simulator_pointer_event(simulator_t *sim, uint32_t type, int x, int y);
void simulator_click(simulator_t *sim, int x, int y);
lv_obj_t *simulator_find_label(lv_obj_t *parent,const char *text);
bool simulator_record_update(void *context,update_action_t action,const char *version);
bool simulator_labels_fit(lv_obj_t *parent);
void simulator_key(simulator_t *sim, SDL_Keycode code, bool down);
void simulator_drag(simulator_t *sim,int x,int from,int to);
int simulator_ui_intent_test(simulator_t *s);
int simulator_r06_budget_test(simulator_t *s);
int simulator_self_test(simulator_t *s, const char *directory);
int simulator_fault_test(simulator_t *s, const char *directory);
int simulator_cd_test(simulator_t *s,const char *directory);
int simulator_sd_test(simulator_t *s,const char *directory);
int simulator_bluetooth_test(simulator_t *s,const char *directory);
int simulator_camera_test(simulator_t *s,const char *directory);
int simulator_microphone_test(simulator_t *s,const char *directory);
int simulator_browser_test(simulator_t *s,const char *directory);
int simulator_youtube_test(simulator_t *s);
bool simulator_diagnostic_time_submit(void *context,app_command_kind_t kind,
                                    unsigned argument,const char *text);
time_status_t simulator_diagnostic_time_snapshot(void *context);
#endif
