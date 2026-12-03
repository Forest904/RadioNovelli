#ifndef RADIO_BROWSER_CLIENT_H
#define RADIO_BROWSER_CLIENT_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>
#include "application/youtube.h"

enum { BROWSER_FRAME_MAX=4*1024*1024 };
typedef struct {
    pid_t pid;
    int input, output;
    bool active, closing, failed, video_active;
    uint32_t close_at;
    unsigned char header[5];
    size_t header_used, used, length;
    unsigned char *payload;
    unsigned char *frame;
    unsigned char *retired_frame;
    size_t frame_size;
    unsigned frame_height;
    unsigned revision;
    bool youtube_ready;
    youtube_player_state_t youtube_state;
    uint32_t youtube_attempt,frame_attempt;
    char status[256], url[2049];
} browser_client_t;

void browser_client_init(browser_client_t *client);
bool browser_client_start(browser_client_t *client);
bool browser_client_start_youtube(browser_client_t *client);
bool browser_client_send(browser_client_t *client,const char *command);
bool browser_client_text(browser_client_t *client,const char *command,const char *text);
void browser_client_poll(browser_client_t *client,uint32_t now);
void browser_client_stop(browser_client_t *client,uint32_t now);
bool browser_client_destroy(browser_client_t *client);
#endif
