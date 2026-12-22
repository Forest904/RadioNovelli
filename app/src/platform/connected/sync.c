#include "src/platform/connected/internal.h"

static unsigned jitter(void)
{
    unsigned n=0;
    if(getrandom(&n,sizeof(n),GRND_NONBLOCK)!=(ssize_t)sizeof(n)) n=(unsigned)time(NULL);
    return n%16;
}
void *connected_work(void *context)
{
    connected_runner_t *r=context;
    char previous_app[80]="";
    connected_read_previous_version(previous_app);
    pthread_mutex_lock(&r->lock);
    strcpy(r->update.previous,previous_app);
    pthread_mutex_unlock(&r->lock);
    connected_config_t cfg;
    if(!connected_config_read(DIRECTORY "/connected.json",&cfg)) return NULL;
    pthread_mutex_lock(&r->lock); r->configured=true; pthread_mutex_unlock(&r->lock);
    char etag[80]="", pending_download[sizeof(r->release.version)]="";
    unsigned failures=0;
    time_t next=0,retry_floor=0,diagnostic_due=0,download_report_due=0;
    uint64_t reported_generation=0;
    pthread_mutex_lock(&r->lock);
    while(!atomic_load(&r->closing)) {
        struct timespec now; clock_gettime(CLOCK_MONOTONIC,&now);
        time_t due=r->pending?retry_floor:next;
        bool diagnostics=cfg.diagnostics && (r->errors || r->catalog_failures);
        if(diagnostics && diagnostic_due<due) due=diagnostic_due;
        if(pending_download[0] && download_report_due<due) due=download_report_due;
        if(r->downloaded_generation!=reported_generation) {
            reported_generation=r->downloaded_generation;
            strcpy(pending_download,r->downloaded_version);
            download_report_due=0;
            due=0;
        }
        if(!r->online || now.tv_sec<due) {
            if(!r->online) pthread_cond_wait(&r->changed,&r->lock);
            else pthread_cond_timedwait(&r->changed,&r->lock,&(struct timespec){.tv_sec=due});
            continue;
        }
        atomic_store(&r->sync_cancel,false);
        if(diagnostics && now.tv_sec>=diagnostic_due) {
            unsigned errors=r->errors,failed=r->catalog_failures;
            pthread_mutex_unlock(&r->lock);
            char body[80];
            if(errors && failed) snprintf(body,sizeof(body),"{\"error\":%u,\"catalog_failed\":%u}",errors,failed);
            else snprintf(body,sizeof(body),"{\"%s\":%u}",errors?"error":"catalog_failed",errors?errors:failed);
            connected_reply_t receipt={0};
            bool sent=connected_post(&cfg,"/api/v1/diagnostics","application/json",body,strlen(body),
                                     &r->sync_cancel,&receipt) && receipt.status==204;
            diagnostic_due=now.tv_sec+(receipt.retry_after>900?receipt.retry_after:900);
            connected_reply_close(&receipt);
            pthread_mutex_lock(&r->lock);
            if(sent) { r->errors-=errors; r->catalog_failures-=failed; }
            continue;
        }
        if(pending_download[0] && now.tv_sec>=download_report_due) {
            pthread_mutex_unlock(&r->lock);
            if(connected_device_status(&cfg,pending_download,&r->sync_cancel)) pending_download[0]=0;
            clock_gettime(CLOCK_MONOTONIC,&now);
            download_report_due=now.tv_sec+60;
            pthread_mutex_lock(&r->lock);
            continue;
        }
        r->pending=false;
        r->update.checking=true;
        atomic_store(&r->sync_cancel,false);
        pthread_mutex_unlock(&r->lock);
        connected_offer_t offer;
        connected_reply_t response={0};
        bool ok=connected_sync(&cfg,etag,&r->sync_cancel,&offer,&response);
        if(ok && !atomic_load(&r->closing) &&
           connected_device_status(&cfg,pending_download,&r->sync_cancel)) pending_download[0]=0;
        if(ok && !atomic_load(&r->closing)) connected_report_ota_events(&cfg,&r->sync_cancel);
        if(ok && response.status==200 && !atomic_load(&r->sync_cancel)) {
            connected_release_t release={0};
            if(offer.release.size) ok=connected_release_offer(&cfg,&offer,&r->sync_cancel,&release);
            pthread_mutex_lock(&r->lock);
            if(r->online && !atomic_load(&r->closing))
                connected_catalog_schedule_locked(r,&offer);
            pthread_mutex_unlock(&r->lock);
            pthread_mutex_lock(&r->lock);
            if(ok && r->online && !atomic_load(&r->sync_cancel)) {
                strcpy(etag,response.etag);
                if(strcmp(r->release.sha256,release.sha256) && !r->update.busy)
                    r->update.notice[0]=0;
                r->release=release;
            } else ok=false;
            pthread_mutex_unlock(&r->lock);
        }
        clock_gettime(CLOCK_MONOTONIC,&now);
        if(ok) { failures=0; retry_floor=0; next=now.tv_sec+21600; }
        else {
            unsigned delay=(15u<<failures)+jitter();
            if(failures<6) ++failures;
            if(delay<response.retry_after) delay=response.retry_after;
            retry_floor=next=now.tv_sec+delay;
        }
        connected_reply_close(&response);
        pthread_mutex_lock(&r->lock);
        r->update.checking=false;
        r->update.checked=ok;
        r->update.check_failed=!ok;
    }
    pthread_mutex_unlock(&r->lock);
    explicit_bzero(&cfg,sizeof(cfg)); return NULL;
}
