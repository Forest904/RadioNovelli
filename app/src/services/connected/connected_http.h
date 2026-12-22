#ifndef RADIO_CONNECTED_HTTP_H
#define RADIO_CONNECTED_HTTP_H
#include "src/core/connectivity/wifi.h"
#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
typedef struct {
    const char *url, *bearer, *etag, *content_type, *ca_file;
    const void *post;
    size_t post_size, limit;
    long timeout_ms;
    const atomic_bool *cancel;
    void (*download_progress)(void *,size_t);
    void *progress_context;
    bool staging_loopback;
} connected_request_t;
typedef struct {
    unsigned char *data;
    size_t size;
    long status;
    unsigned retry_after;
    char etag[80];
    char session[65];
} connected_reply_t;
/* Worker only. Release the reply even on transfer or HTTP errors. */
bool connected_http(const connected_request_t *request, connected_reply_t *reply);
wifi_internet_t wifi_portal_probe(const atomic_bool *cancel);
void connected_reply_close(connected_reply_t *reply);
#endif
