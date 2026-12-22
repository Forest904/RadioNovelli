#define _POSIX_C_SOURCE 200809L
#include "src/platform/connected/connected_runner.h"
#include "src/services/connected/web_directory_client.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

static atomic_bool catalog_entered,directory_entered,download_entered,music_entered;
static atomic_bool release_catalog,release_directory;

static void pause_ms(void)
{
    nanosleep(&(struct timespec){.tv_nsec=1000000},NULL);
}
static void wait_flag(atomic_bool *flag)
{
    for(unsigned i=0;i<5000 && !atomic_load(flag);++i) pause_ms();
    assert(atomic_load(flag));
}
bool __wrap_connected_config_read(const char *path,connected_config_t *cfg)
{
    (void)path;
    *cfg=(connected_config_t){.staging=true};
    strcpy(cfg->origin,"http://127.0.0.1:1");
    return true;
}
bool __wrap_connected_sync(const connected_config_t *cfg,const char *etag,const atomic_bool *cancel,
                           connected_offer_t *offer,connected_reply_t *reply)
{
    (void)cfg; (void)cancel;
    *offer=(connected_offer_t){.fm={.size=1},.release={.size=1}};
    strcpy(offer->fm.hash,"catalog");
    strcpy(offer->version,"fixture-update");
    *reply=(connected_reply_t){.status=*etag?304:200};
    strcpy(reply->etag,"\"fixture\"");
    return true;
}
bool __wrap_connected_release_offer(const connected_config_t *cfg,const connected_offer_t *offer,
                                    const atomic_bool *cancel,connected_release_t *release)
{
    (void)cfg; (void)cancel;
    *release=(connected_release_t){.bytes=128};
    strcpy(release->version,offer->version);
    memset(release->sha256,'a',64);
    release->sha256[64]=0;
    return true;
}
bool __wrap_connected_device_status(const connected_config_t *cfg,const char *version,
                                    const atomic_bool *cancel)
{ (void)cfg; (void)version; (void)cancel; return true; }
connected_catalog_t *__wrap_connected_catalog_fetch(const connected_config_t *cfg,
    const connected_offer_t *offer,const atomic_bool *cancel)
{
    (void)cfg; (void)offer;
    atomic_store(&catalog_entered,true);
    while(!atomic_load(&release_catalog) && !atomic_load(cancel)) pause_ms();
    return NULL; /* Disk is never opened by this fixture. */
}
bool __wrap_web_directory_fetch(const connected_config_t *cfg,const atomic_bool *cancel,
                                web_directory_page_t *page)
{
    (void)cfg;
    atomic_store(&directory_entered,true);
    while(!atomic_load(&release_directory) && !atomic_load(cancel)) pause_ms();
    page->status=WEB_DIRECTORY_READY;
    page->count=1;
    strcpy(page->stations[0].name,page->query.filter[0]);
    /* Deliberately return an obsolete success to exercise generation checking. */
    return true;
}
bool __wrap_connected_artifact_progress(const connected_config_t *cfg,const connected_artifact_t *artifact,
                               size_t limit,const atomic_bool *cancel,connected_reply_t *reply,
                               void (*progress)(void *,size_t),void *context)
{
    if(progress) progress(context,artifact->size/2);
    (void)cfg; (void)artifact; (void)limit; (void)cancel;
    *reply=(connected_reply_t){0};
    atomic_store(&download_entered,true);
    return false; /* No staged ELF is written. */
}
bool __wrap_connected_post(const connected_config_t *cfg,const char *path,const char *type,
                           const void *body,size_t size,const atomic_bool *cancel,connected_reply_t *reply)
{
    (void)cfg; (void)type; (void)body; (void)size; (void)cancel;
    if(!strcmp(path,"/api/v1/music/recognize")) atomic_store(&music_entered,true);
    *reply=(connected_reply_t){.status=204};
    return true;
}

int main(void)
{
    connected_runner_t r;
    assert(connected_runner_start(&r));
    connected_runner_network(&r,true);
    wait_flag(&catalog_entered);
    update_status_t update={0};
    for(unsigned i=0;i<5000;++i) {
        connected_update_snapshot(&r,&update);
        if(update.checked && !update.checking) break;
        pause_ms();
    }
    assert(update.checked && !update.check_failed && !strcmp(update.available,"fixture-update"));
    web_directory_query_t query={0};
    strcpy(query.filter[0],"old");
    assert(connected_directory_request(&r,&query));
    wait_flag(&directory_entered);
    assert(connected_update_request(&r,UPDATE_DOWNLOAD,"fixture-update"));
    wait_flag(&download_entered);
    assert(!atomic_load(&release_catalog) && !atomic_load(&release_directory));
    assert(connected_music_request(&r,RADIO_WEB));
    static int16_t pcm[48000*2];
    for(unsigned i=0;i<20;++i) music_clip_feed(RADIO_WEB,pcm,48000,48000);
    wait_flag(&music_entered);
    strcpy(query.filter[0],"latest");
    assert(connected_directory_request(&r,&query));
    atomic_store(&release_directory,true);
    web_directory_page_t page={0};
    for(unsigned i=0;i<5000 && !connected_directory_take(&r,&page);++i) pause_ms();
    assert(page.status==WEB_DIRECTORY_READY && !strcmp(page.stations[0].name,"latest"));
    atomic_store(&release_catalog,true);
    for(unsigned i=0;i<5000;++i) {
        pthread_mutex_lock(&r.lock);
        bool failed=r.catalog_failed;
        pthread_mutex_unlock(&r.lock);
        if(failed) break;
        pause_ms();
    }
    connected_update_snapshot(&r,&update);
    assert(update.checked && !update.check_failed && !strcmp(update.available,"fixture-update"));
    connected_runner_network(&r,false);
    assert(connected_runner_close(&r));
    puts("PASS independent catalog, directory, recognition and update workers; obsolete directory result discarded");
}
