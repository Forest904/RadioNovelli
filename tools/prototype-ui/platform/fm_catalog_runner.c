#define _GNU_SOURCE
#include "platform/fm_catalog_runner.h"
#include <stdio.h>
#include <string.h>
#include <time.h>

static uint32_t clock_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC,&t);
    return (uint32_t)((uint64_t)t.tv_sec*1000+t.tv_nsec/1000000);
}

static void append_frequency(fm_catalog_runner_t *r,unsigned khz,bool saved)
{
    unsigned i=r->displayed;
    if(i>=FM_SCAN_CAPACITY) return;
    snprintf(r->titles[i],sizeof(r->titles[i]),"FM %u,%02u",khz/1000,(khz%1000)/10);
    snprintf(r->details[i],sizeof(r->details[i]),saved?"%u,%02u MHz - salvata":"%u,%02u MHz",
             khz/1000,(khz%1000)/10);
    r->items[i]=(radio_item_t){r->titles[i],r->details[i],khz};
    r->catalog->sources[RADIO_FM].count=++r->displayed;
}

void fm_catalog_runner_init(fm_catalog_runner_t *r,bool enabled,radio_catalog_t *catalog)
{
    memset(r,0,sizeof(*r));
    r->enabled=enabled;
    r->catalog=catalog;
    fm_scan_init(&r->scan);
    station_cache_writer_init(&r->writer);
    station_cache_status_t status=enabled?
        station_cache_load("/persist/radio4g-data/v1",STATION_FM,&r->cache):CACHE_MISSING;
    r->have_cache=status==CACHE_VALID;
    r->cache_blocked=status!=CACHE_VALID && status!=CACHE_MISSING;
    r->cache_loaded_display=r->have_cache;
    r->cache_error_display=r->cache_blocked;
    r->scan_enabled=!r->have_cache;
    r->cache_generation=r->have_cache?r->cache.generation:0;
    FILE *boot=fopen("/proc/sys/kernel/random/boot_id","r");
    if(boot) {
        if(!fgets(r->boot_id,sizeof(r->boot_id),boot)) r->boot_id[0]=0;
        fclose(boot);
    }
    printf("STATION_CACHE_LOAD kind=1 status=%u count=%u generation=%llu reception_verified=0\n",
        status,r->have_cache?r->cache.count:0,(unsigned long long)r->cache_generation);
    if(enabled) catalog->sources[RADIO_FM]=(radio_collection_t){r->items,0};
    if(r->have_cache) {
        for(unsigned i=0;i<r->cache.count;i++)
            append_frequency(r,r->cache.entries[i].key,true);
        /* No tuner lease was acquired to read a verified persistent cache. */
        atomic_store(&r->scan.released,true);
    }
}

void fm_catalog_runner_start(fm_catalog_runner_t *r,app_runtime_t *runtime)
{
    if(!r->enabled || !r->scan_enabled || !app_runtime_scan_acquire(runtime)) return;
    if(!fm_scan_start(&r->scan)) {
        app_runtime_scan_finished(runtime,true);
        fprintf(stderr,"FM_SCAN_START_FAILED\n");
    }
}

bool fm_catalog_runner_step(fm_catalog_runner_t *r,app_runtime_t *runtime,
                            app_scan_inputs_t input,bool trusted_time)
{
    if(!r->enabled) return false;
    bool dirty=false;
    if(station_cache_writer_poll(&r->writer)) {
        app_runtime_writer_finished(runtime,SERVICE_CACHE,r->writer.success);
        r->cache_error_display=!r->writer.success;
        if(r->writer.success) r->cache_generation=r->writer.snapshot.generation;
        else r->cache_blocked=true;
        dirty=true;
    }
    input.scan_enabled=r->scan_enabled;
    input.scan_running=r->scan.running;
    input.scan_complete=r->scan.complete;
    input.scan_failed=r->scan.failed;
    input.cache_writer_running=r->writer.running;
    input.cache_pending=r->cache_pending;
    if(app_runtime_scan_plan(runtime,input).cancel) fm_scan_cancel(&r->scan);
    fm_scan_poll(&r->scan);
    if(app_runtime_scan_token(runtime) && !r->scan.running)
        app_runtime_scan_finished(runtime,atomic_load(&r->scan.released) && !r->scan.failed);
    input.scan_running=r->scan.running;
    input.scan_complete=r->scan.complete;
    input.scan_failed=r->scan.failed;
    app_scan_plan_t plan=app_runtime_scan_plan(runtime,input);
    if(plan.reset) {
        fm_scan_reset(&r->scan);
        r->scan_enabled=true;
        r->scan_recorded=false;
        if(!r->have_cache) {
            r->displayed=0;
            r->catalog->sources[RADIO_FM].count=0;
        }
        app_runtime_scan_rescan_ack(runtime);
        dirty=true;
    }
    if(plan.start && app_runtime_scan_acquire(runtime)) {
        if(fm_scan_start(&r->scan)) r->scan_recorded=false;
        else app_runtime_scan_finished(runtime,true);
    }
    unsigned available=atomic_load(&r->scan.count);
    bool finished=!r->scan.running && atomic_load(&r->scan.done) && !r->scan_recorded;
    bool complete=finished && r->scan.complete && !r->scan.failed &&
        atomic_load(&r->scan.released);
    if(complete) {
        r->displayed=0;
        r->catalog->sources[RADIO_FM].count=0;
        r->cache_loaded_display=false;
        r->have_cache=true; /* Retain a complete catalog if a later scan fails. */
        dirty=true;
    }
    while((!r->have_cache || complete) && r->displayed<available) {
        append_frequency(r,r->scan.frequencies[r->displayed],false);
        dirty=true;
    }
    if(finished) {
        r->scan_recorded=true;
        if(complete && !r->cache_blocked && r->cache_generation<UINT64_MAX) {
            memset(&r->cache,0,sizeof(r->cache));
            r->cache.kind=STATION_FM;
            r->cache.count=available;
            r->cache.generation=r->cache_generation+1;
            struct timespec mono;
            clock_gettime(CLOCK_MONOTONIC,&mono);
            r->cache.monotonic_seconds=(uint64_t)mono.tv_sec;
            if(trusted_time && time(NULL)>0) r->cache.utc_seconds=(uint64_t)time(NULL);
            memcpy(r->cache.boot_id,r->boot_id,sizeof(r->cache.boot_id));
            for(unsigned i=0;i<available;i++) r->cache.entries[i].key=r->scan.frequencies[i];
            r->cache_pending=true;
            ++r->cache_request_id;
        }
    }
    if(r->cache_pending && !r->writer.running &&
       app_runtime_writer_request(runtime,SERVICE_CACHE,r->cache_request_id)) {
        r->cache_pending=false;
        if(!station_cache_writer_start(&r->writer,&r->cache)) {
            app_runtime_writer_finished(runtime,SERVICE_CACHE,false);
            r->cache_blocked=r->cache_error_display=true;
            dirty=true;
        }
    }
    if(app_runtime_scan_observe(runtime,r->scan.running,r->scan.complete,r->scan.failed,
       r->cache_loaded_display,r->cache_error_display)) dirty=true;
    return dirty;
}

bool fm_catalog_runner_close_hardware(fm_catalog_runner_t *r)
{
    if(r->enabled) {
        fm_scan_cancel(&r->scan);
        uint32_t start=clock_ms();
        while(r->scan.running && clock_ms()-start<15000) {
            fm_scan_poll(&r->scan);
            const struct timespec pause={0,10000000};
            nanosleep(&pause,NULL);
        }
    }
    return !r->enabled || (!r->scan.running && atomic_load(&r->scan.released) &&
        !r->scan.failed);
}

bool fm_catalog_runner_close_observe(fm_catalog_runner_t *r,app_runtime_t *runtime,
                                     bool hardware_safe)
{
    if(r->enabled) app_runtime_scan_finished(runtime,hardware_safe);
    return !r->enabled || (hardware_safe &&
        !app_runtime_resource_active(runtime,SERVICE_SCAN));
}

bool fm_catalog_runner_close(fm_catalog_runner_t *r,app_runtime_t *runtime)
{
    bool safe=fm_catalog_runner_close_hardware(r);
    return fm_catalog_runner_close_observe(r,runtime,safe);
}

void fm_catalog_runner_close_writer(fm_catalog_runner_t *r,app_runtime_t *runtime)
{
    bool joined=station_cache_writer_close(&r->writer);
    app_runtime_writer_finished(runtime,SERVICE_CACHE,joined && r->writer.success);
    if(r->cache_pending) app_runtime_writer_cancel_pending(runtime,SERVICE_CACHE);
}

bool fm_catalog_runner_running(const fm_catalog_runner_t *r)
{ return r->enabled && r->scan.running; }
bool fm_catalog_runner_released(const fm_catalog_runner_t *r)
{ return !r->enabled || (!r->scan.running && atomic_load(&r->scan.released)); }
bool fm_catalog_runner_cache_pending(const fm_catalog_runner_t *r)
{ return r->cache_pending; }
