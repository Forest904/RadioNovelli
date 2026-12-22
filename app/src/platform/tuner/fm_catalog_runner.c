#define _GNU_SOURCE
#include "src/platform/tuner/fm_catalog_runner.h"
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
    const char *name=saved?r->cache.entries[i].name:r->scan.names[i];
    if(name && name[0]) memmove(r->titles[i],name,strlen(name)+1);
    else snprintf(r->titles[i],sizeof(r->titles[i]),"FM %u,%02u",khz/1000,(khz%1000)/10);
    snprintf(r->details[i],sizeof(r->details[i]),saved?"%u,%02u MHz - salvata":"%u,%02u MHz",
             khz/1000,(khz%1000)/10);
    r->items[i]=(radio_item_t){r->titles[i],r->details[i],khz};
    r->catalog->sources[RADIO_FM].count=++r->displayed;
}

static void publish_dab(fm_catalog_runner_t *r)
{
    for(unsigned i=0;i<r->dab_cache.count;++i)
        r->dab_items[i]=(radio_item_t){r->dab_cache.entries[i].name,
            r->dab_cache.entries[i].ensemble,0};
    r->catalog->sources[RADIO_DAB]=(radio_collection_t){r->dab_items,r->dab_cache.count};
}

bool fm_catalog_runner_observe_rds(fm_catalog_runner_t *r,const fm_rds_t *rds,
                                   bool trusted_time)
{
    if(!rds || !rds->valid || !rds->pi || !rds->name[0]) {
        /* Stop, tune change or a failed observation breaks continuity. */
        r->rds_candidate_count=0;
        memset(&r->rds_candidate,0,sizeof(r->rds_candidate));
        return false;
    }
    if(!r->enabled || !r->have_cache || r->cache_blocked || r->cache_pending ||
       r->writer.running ||
       !rds->sample_generation || rds->sample_generation==r->rds_last_sample ||
       r->cache_generation==UINT64_MAX) return false;
    r->rds_last_sample=rds->sample_generation;
    if(r->rds_candidate.valid && r->rds_candidate.frequency==rds->frequency &&
       r->rds_candidate.pi==rds->pi && !strcmp(r->rds_candidate.name,rds->name)) {
        if(r->rds_candidate_count<2) ++r->rds_candidate_count;
    }
    else {
        r->rds_candidate=*rds;
        r->rds_candidate_count=1;
    }
    if(r->rds_candidate_count<2) return false;
    for(unsigned i=0;i<r->cache.count;i++) {
        station_entry_t *entry=&r->cache.entries[i];
        if(entry->key!=rds->frequency) continue;
        size_t length=strnlen(rds->name,sizeof(rds->name));
        if(length>=sizeof(entry->name)) return false;
        if(entry->service_hash[0]==(unsigned char)(rds->pi>>8) &&
           entry->service_hash[1]==(unsigned char)rds->pi &&
           !strcmp(entry->name,rds->name)) return false;
        memmove(entry->name,rds->name,length+1);
        entry->service_hash[0]=(unsigned char)(rds->pi>>8);
        entry->service_hash[1]=(unsigned char)rds->pi;
        memmove(r->titles[i],entry->name,length+1);
        r->cache.generation=r->cache_generation+1;
        struct timespec mono;
        clock_gettime(CLOCK_MONOTONIC,&mono);
        r->cache.monotonic_seconds=(uint64_t)mono.tv_sec;
        r->cache.utc_seconds=trusted_time && time(NULL)>0?(uint64_t)time(NULL):0;
        memcpy(r->cache.boot_id,r->boot_id,sizeof(r->cache.boot_id));
        r->cache_pending=true;
        ++r->cache_request_id;
        printf("FM_CATALOG_NAME khz=%u pi=%04x generation=%llu\n",rds->frequency,
            rds->pi,(unsigned long long)r->cache.generation);
        return true;
    }
    return false;
}

void fm_catalog_runner_init(fm_catalog_runner_t *r,bool enabled,radio_catalog_t *catalog)
{
    memset(r,0,sizeof(*r));
    r->enabled=enabled;
    r->catalog=catalog;
    fm_scan_init(&r->scan);
    /* No scanner worker owns the tuner until a scan actually starts. */
    atomic_store(&r->scan.released,true);
    station_cache_writer_init(&r->writer);
    station_cache_status_t status=enabled?
        station_cache_load("/persist/radio4g-data/v1",STATION_FM,&r->cache):CACHE_MISSING;
    r->have_cache=status==CACHE_VALID || status==CACHE_RECOVERED;
    r->cache_blocked=status!=CACHE_VALID && status!=CACHE_MISSING;
    r->cache_loaded_display=r->have_cache;
    r->cache_error_display=r->cache_blocked;
    /* A missing cache is not consent to seize the tuner at every boot.
     * Direct tuning remains available; Info starts an explicit scan. */
    r->scan_enabled=false;
    r->cache_generation=r->have_cache?r->cache.generation:0;
    station_cache_status_t dab_status=enabled?
        station_cache_load("/persist/radio4g-data/v1",STATION_DAB,&r->dab_cache):CACHE_MISSING;
    r->dab_blocked=dab_status!=CACHE_VALID && dab_status!=CACHE_MISSING;
    r->dab_error=r->dab_blocked;
    if(dab_status==CACHE_VALID || dab_status==CACHE_RECOVERED) {
        r->dab_generation=r->dab_cache.generation;
        publish_dab(r); /* Cold cache remains unverified until explicit enumeration. */
    }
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
    r->scan.trace_token=app_runtime_scan_token(runtime);
    r->scan.trace_generation=runtime->scan_generation;
    r->scan_owned=true;
    if(!fm_scan_start(&r->scan)) {
        app_runtime_scan_finished(runtime,true);
        r->scan_owned=false;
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
        if(r->writer.snapshot.kind==STATION_DAB) {
            r->dab_error=!r->writer.success;
            if(r->writer.success) r->dab_generation=r->writer.snapshot.generation;
            else r->dab_blocked=true;
        } else {
            r->cache_error_display=!r->writer.success;
            if(r->writer.success) r->cache_generation=r->writer.snapshot.generation;
            else r->cache_blocked=true;
        }
        dirty=true;
    }
    input.scan_enabled=r->scan_enabled;
    input.scan_running=r->scan.running;
    input.scan_complete=r->scan.complete;
    input.scan_failed=r->scan.failed;
    input.cache_writer_running=r->writer.running;
    input.cache_pending=r->cache_pending || r->dab_pending;
    if(app_runtime_scan_plan(runtime,input).cancel) fm_scan_cancel(&r->scan);
    fm_scan_poll(&r->scan);
    if(r->scan_owned && app_runtime_scan_token(runtime) && !r->scan.running) {
        /* Lease release is a hardware fact. A failed/incomplete catalog is
         * reported separately and must not strand subsequent FM playback. */
        if(r->scan.mode) fprintf(stderr,"DAB_LEASE_RELEASE_BEGIN mono_ms=%u token=%llu hardware_released=%u\n",
            clock_ms(),(unsigned long long)app_runtime_scan_token(runtime),(unsigned)atomic_load(&r->scan.released));
        app_runtime_scan_finished(runtime,atomic_load(&r->scan.released));
        if(r->scan.mode) fprintf(stderr,"DAB_LEASE_RELEASE_END mono_ms=%u token=%llu\n",
            clock_ms(),(unsigned long long)app_runtime_scan_token(runtime));
        r->scan_owned=false;
    }
    input.scan_running=r->scan.running;
    input.scan_complete=r->scan.complete;
    input.scan_failed=r->scan.failed;
    app_scan_plan_t plan=app_runtime_scan_plan(runtime,input);
    if(plan.reset) {
        fm_scan_reset(&r->scan);
        r->scan.mode=runtime->scan_mode;
        if(r->scan.mode) { r->dab_verified=false; ++r->dab_revision; }
        r->scan_enabled=true;
        r->scan_recorded=false;
        if(!r->scan.mode && !r->have_cache) {
            r->displayed=0;
            r->catalog->sources[RADIO_FM].count=0;
        }
        app_runtime_scan_rescan_ack(runtime);
        dirty=true;
    }
    if(plan.start && app_runtime_scan_acquire(runtime)) {
        r->scan.trace_token=app_runtime_scan_token(runtime);
        r->scan.trace_generation=runtime->scan_generation;
        if(r->scan.mode) fprintf(stderr,"DAB_LEASE_ACQUIRED mono_ms=%u token=%llu mode=%u\n",
            clock_ms(),(unsigned long long)app_runtime_scan_token(runtime),r->scan.mode);
        r->scan_owned=true;
        if(fm_scan_start(&r->scan)) r->scan_recorded=false;
        else {
            app_runtime_scan_finished(runtime,true); r->scan_owned=false;
            if(r->scan.mode) fprintf(stderr,"DAB_LEASE_START_FAILED mono_ms=%u token=%llu\n",
                clock_ms(),(unsigned long long)app_runtime_scan_token(runtime));
        }
    }
    unsigned available=atomic_load(&r->scan.count);
    bool finished=!r->scan.running && atomic_load(&r->scan.done) && !r->scan_recorded;
    bool complete=finished && r->scan.complete && !r->scan.failed &&
        atomic_load(&r->scan.released);
    if(complete && !r->scan.mode) {
        r->displayed=0;
        r->catalog->sources[RADIO_FM].count=0;
        r->cache_loaded_display=false;
        r->have_cache=true; /* Retain a complete catalog if a later scan fails. */
        dirty=true;
    }
    while(!r->scan.mode && (!r->have_cache || complete) && r->displayed<available) {
        append_frequency(r,r->scan.frequencies[r->displayed],false);
        dirty=true;
    }
    if(finished) {
        /* A cancelled scan is terminal until another explicit refresh. */
        r->scan_enabled=false;
        r->scan_recorded=true;
        if(complete && r->scan.mode && r->dab_generation<UINT64_MAX) {
            station_cache_t next={0};
            next.kind=STATION_DAB;
            next.count=available;
            next.generation=r->dab_generation+1;
            struct timespec mono; clock_gettime(CLOCK_MONOTONIC,&mono);
            next.monotonic_seconds=(uint64_t)mono.tv_sec;
            next.utc_seconds=trusted_time && time(NULL)>0?(uint64_t)time(NULL):0;
            memcpy(next.boot_id,r->boot_id,sizeof(r->boot_id));
            bool valid=available<=DAB_SERVICES_MAX;
            for(unsigned i=0;valid && i<available;++i) {
                station_entry_t *e=&next.entries[i];
                e->key=i;
                memcpy(e->name,r->scan.names[i],sizeof(e->name));
                memcpy(e->ensemble,r->scan.ensembles[i],sizeof(e->ensemble));
                valid=station_cache_dab_hash(r->scan.dab_info[i],e->service_hash) && valid;
                memcpy(r->dab_info[i],r->scan.dab_info[i],DAB_INFO_SIZE);
            }
            r->dab_verified=valid;
            if(valid) {
                r->dab_cache=next;
                publish_dab(r);
                r->dab_pending=!r->dab_blocked;
                ++r->dab_revision;
                ++r->cache_request_id;
            }
            dirty=true;
        }
        if(complete && !r->scan.mode && !r->cache_blocked && r->cache_generation<UINT64_MAX) {
            memset(&r->cache,0,sizeof(r->cache));
            r->cache.kind=STATION_FM;
            r->cache.count=available;
            r->cache.generation=r->cache_generation+1;
            struct timespec mono;
            clock_gettime(CLOCK_MONOTONIC,&mono);
            r->cache.monotonic_seconds=(uint64_t)mono.tv_sec;
            if(trusted_time && time(NULL)>0) r->cache.utc_seconds=(uint64_t)time(NULL);
            memcpy(r->cache.boot_id,r->boot_id,sizeof(r->cache.boot_id));
            for(unsigned i=0;i<available;i++) {
                station_entry_t *entry=&r->cache.entries[i];
                entry->key=r->scan.frequencies[i];
                memcpy(entry->name,r->scan.names[i],sizeof(entry->name));
                entry->service_hash[0]=(unsigned char)(r->scan.pi[i]>>8);
                entry->service_hash[1]=(unsigned char)r->scan.pi[i];
            }
            r->cache_pending=true;
            ++r->cache_request_id;
        }
    }
    if((r->cache_pending || r->dab_pending) && !r->writer.running &&
       app_runtime_writer_request(runtime,SERVICE_CACHE,r->cache_request_id)) {
        bool dab=!r->cache_pending;
        if(dab) r->dab_pending=false; else r->cache_pending=false;
        if(!station_cache_writer_start(&r->writer,dab?&r->dab_cache:&r->cache)) {
            app_runtime_writer_finished(runtime,SERVICE_CACHE,false);
            if(dab) r->dab_blocked=r->dab_error=true;
            else r->cache_blocked=r->cache_error_display=true;
            dirty=true;
        }
    }
    if(app_runtime_scan_observe(runtime,r->scan.running,r->scan.complete,r->scan.failed,
       r->cache_loaded_display,r->cache_error_display)) dirty=true;
    runtime->dab_verified=r->dab_verified && !runtime->scan_rescan_requested;
    runtime->dab_cache_error=r->dab_error;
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
    /* A scan may fail functionally after the worker has released the tuner.
     * Shutdown depends on release, not on whether a catalog was produced. */
    return !r->enabled || (!r->scan.running && atomic_load(&r->scan.released));
}

bool fm_catalog_runner_close_observe(fm_catalog_runner_t *r,app_runtime_t *runtime,
                                     bool hardware_safe)
{
    if(r->enabled && r->scan_owned) {
        app_runtime_scan_finished(runtime,hardware_safe);
        r->scan_owned=false;
    }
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
    if(r->cache_pending || r->dab_pending) app_runtime_writer_cancel_pending(runtime,SERVICE_CACHE);
}

bool fm_catalog_runner_running(const fm_catalog_runner_t *r)
{ return r->enabled && r->scan.running; }
bool fm_catalog_runner_released(const fm_catalog_runner_t *r)
{ return !r->enabled || (!r->scan.running && atomic_load(&r->scan.released)); }
bool fm_catalog_runner_cache_pending(const fm_catalog_runner_t *r)
{ return r->cache_pending || r->dab_pending; }
