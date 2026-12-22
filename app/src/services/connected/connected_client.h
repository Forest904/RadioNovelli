#ifndef RADIO_CONNECTED_CLIENT_H
#define RADIO_CONNECTED_CLIENT_H
#include "src/application/ports/youtube.h"
#include "src/services/connected/connected_http.h"
#include "src/services/connected/connected_release.h"

#ifndef RADIO_CONNECTED_VERSION
#define RADIO_CONNECTED_VERSION "connected-4"
#endif
#define RADIO_CONNECTED_MODEL "Radio4G"
typedef struct {
    char origin[256],token[256],ca_file[512];
    unsigned char public_key[32];
    unsigned cohort;
    bool staging,diagnostics;
} connected_config_t;
typedef struct {
    char path[80],hash[65];
    size_t size;
} connected_artifact_t;
typedef struct {
    connected_artifact_t fm,web,release;
    char version[80];
} connected_offer_t;
bool connected_config_read(const char *path,connected_config_t *cfg);
bool connected_sync(const connected_config_t *,const char *etag,const atomic_bool *,
                    connected_offer_t *,connected_reply_t *);
bool connected_artifact_progress(const connected_config_t *,const connected_artifact_t *,size_t,
                                 const atomic_bool *,connected_reply_t *,void (*)(void *,size_t),void *);
bool connected_artifact(const connected_config_t *,const connected_artifact_t *,
                        size_t limit,const atomic_bool *,connected_reply_t *);
bool connected_descriptor(const void *json,connected_artifact_t *out);
bool connected_release_offer(const connected_config_t *,const connected_offer_t *,
                             const atomic_bool *,connected_release_t *);
bool connected_post(const connected_config_t *,const char *path,const char *type,
                    const void *,size_t,const atomic_bool *,connected_reply_t *);
bool connected_update_event(const connected_config_t *,const char *event_json,const atomic_bool *);
bool connected_device_status(const connected_config_t *,const char *downloaded,const atomic_bool *);
bool connected_support_exchange(const connected_config_t *,const char *,const atomic_bool *,connected_reply_t *);
youtube_search_result_t connected_youtube_search(const connected_config_t *,const char *,
                                                  const atomic_bool *);
#endif
