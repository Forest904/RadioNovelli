#ifndef RADIO_CONNECTED_RUNNER_H
#define RADIO_CONNECTED_RUNNER_H
#include "src/services/connected/connected_catalog.h"
#include <pthread.h>
#include "src/application/updates/update_status.h"
#include <sys/types.h>
#include "src/services/media/music_clip.h"
#include "src/services/connected/web_directory.h"
typedef struct {
    pthread_t thread;
    pthread_mutex_t lock;
    pthread_cond_t changed;
    atomic_bool closing,sync_cancel;
    bool started,online,pending;
    unsigned errors,catalog_failures;
    connected_catalog_t *ready;
    connected_release_t release;
    char staged_hash[65], update_attempt[33];
    update_status_t update;
    update_action_t update_action;
    bool update_queued, install_screen_ready;
    connected_release_t update_offer;
    pthread_t update_thread,catalog_thread,directory_thread,music_thread;
    pthread_cond_t update_changed,catalog_changed,directory_changed,music_changed;
    bool update_started,catalog_started,directory_started,music_started;
    atomic_bool update_cancel,catalog_cancel,directory_cancel;
    bool catalog_pending,catalog_busy,catalog_failed,discovery_reaped;
    uint64_t catalog_generation;
    connected_offer_t catalog_offer;
    char downloaded_version[80];
    uint64_t downloaded_generation;
    pid_t installer;
    bool configured,recognizing;
    unsigned music_generation;
    atomic_bool cancel_music;
    char music_result[512],music_query[256];
    pthread_t youtube_thread;
    pthread_cond_t youtube_changed;
    atomic_bool cancel_youtube;
    bool youtube_started,youtube_configured,youtube_pending;
    uint64_t youtube_generation;
    char youtube_query[YOUTUBE_QUERY_BYTES];
    youtube_search_result_t youtube_result;
    pthread_t support_thread;
    pthread_cond_t support_changed;
    atomic_bool support_cancel;
    bool support_started,support_sent;
    uint64_t support_generation;
    time_t support_until;
    char support_id[9];
    bool directory_pending, directory_ready;
    unsigned directory_generation;
    web_directory_query_t directory_query;
    web_directory_page_t directory_page;
} connected_runner_t;
bool connected_runner_start(connected_runner_t *);
void connected_runner_network(connected_runner_t *,bool online);
void connected_runner_error(connected_runner_t *);
bool connected_update_request(void *context,update_action_t action,const char *version);
void connected_update_screen_ready(connected_runner_t *);
void connected_update_snapshot(connected_runner_t *,update_status_t *);
void connected_support_enable(void *,bool);
int connected_install_staged(const char *,const char *,const char *);
bool connected_ota_record(const char *,const char *);
bool connected_music_request(void *,radio_source_t);
void connected_music_cancel(connected_runner_t *);
bool connected_music_snapshot(connected_runner_t *,char result[512],char query[256]);
bool connected_directory_request(void *, const web_directory_query_t *);
bool connected_directory_take(connected_runner_t *, web_directory_page_t *);
youtube_search_port_t connected_youtube_port(connected_runner_t *);
connected_catalog_t *connected_runner_take(connected_runner_t *);
bool connected_runner_close(connected_runner_t *);
#endif
