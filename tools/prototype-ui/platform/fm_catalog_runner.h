#ifndef RADIO_FM_CATALOG_RUNNER_H
#define RADIO_FM_CATALOG_RUNNER_H

#include "application/runtime.h"
#include "core/catalog.h"
#include "platform/fm_scan.h"
#include "platform/station_cache.h"

typedef struct {
    fm_scan_t scan;
    station_cache_t cache;
    station_cache_writer_t writer;
    radio_item_t items[FM_SCAN_CAPACITY];
    char titles[FM_SCAN_CAPACITY][32],details[FM_SCAN_CAPACITY][32];
    radio_catalog_t *catalog;
    unsigned displayed;
    bool enabled,have_cache,cache_blocked,cache_loaded_display,cache_error_display;
    bool scan_enabled,scan_recorded,cache_pending;
    uint64_t cache_generation,cache_request_id;
    char boot_id[37];
} fm_catalog_runner_t;

void fm_catalog_runner_init(fm_catalog_runner_t *runner,bool enabled,radio_catalog_t *catalog);
void fm_catalog_runner_start(fm_catalog_runner_t *runner,app_runtime_t *runtime);
bool fm_catalog_runner_step(fm_catalog_runner_t *runner,app_runtime_t *runtime,
                            app_scan_inputs_t inputs,bool trusted_time);
bool fm_catalog_runner_close(fm_catalog_runner_t *runner,app_runtime_t *runtime);
/* Hardware polling may run off the UI thread; observe the lease only after reaping. */
bool fm_catalog_runner_close_hardware(fm_catalog_runner_t *runner);
bool fm_catalog_runner_close_observe(fm_catalog_runner_t *runner,app_runtime_t *runtime,
                                     bool hardware_safe);
void fm_catalog_runner_close_writer(fm_catalog_runner_t *runner,app_runtime_t *runtime);
bool fm_catalog_runner_running(const fm_catalog_runner_t *runner);
bool fm_catalog_runner_released(const fm_catalog_runner_t *runner);
bool fm_catalog_runner_cache_pending(const fm_catalog_runner_t *runner);

#endif
