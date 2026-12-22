#ifndef RADIO_FM_CATALOG_RUNNER_H
#define RADIO_FM_CATALOG_RUNNER_H

#include "src/application/runtime.h"
#include "src/core/player/catalog.h"
#include "src/platform/tuner/fm_scan.h"
#include "src/platform/storage/station_cache.h"
#include "src/services/radio/fm_rds.h"

typedef struct {
    fm_scan_t scan;
    station_cache_t cache;
    station_cache_t dab_cache;
    radio_item_t dab_items[DAB_SERVICES_MAX];
    uint64_t dab_generation,dab_revision;
    bool dab_blocked,dab_error,dab_pending,dab_verified;
    uint8_t dab_info[DAB_SERVICES_MAX][DAB_INFO_SIZE];
    station_cache_writer_t writer;
    radio_item_t items[FM_SCAN_CAPACITY];
    char titles[FM_SCAN_CAPACITY][97],details[FM_SCAN_CAPACITY][32];
    radio_catalog_t *catalog;
    unsigned displayed;
    bool enabled,have_cache,cache_blocked,cache_loaded_display,cache_error_display;
    bool scan_enabled,scan_recorded,scan_owned,cache_pending;
    uint64_t cache_generation,cache_request_id;
    fm_rds_t rds_candidate;
    uint32_t rds_last_sample;
    unsigned rds_candidate_count;
    char boot_id[37];
} fm_catalog_runner_t;

void fm_catalog_runner_init(fm_catalog_runner_t *runner,bool enabled,radio_catalog_t *catalog);
void fm_catalog_runner_start(fm_catalog_runner_t *runner,app_runtime_t *runtime);
bool fm_catalog_runner_step(fm_catalog_runner_t *runner,app_runtime_t *runtime,
                            app_scan_inputs_t inputs,bool trusted_time);
/* Called on the application thread after a same-tune, same-PI RDS observation. */
bool fm_catalog_runner_observe_rds(fm_catalog_runner_t *runner,
                                   const fm_rds_t *rds,bool trusted_time);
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
