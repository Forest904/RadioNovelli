#ifndef RADIO_BROWSER_CLIENT_H
#define RADIO_BROWSER_CLIENT_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>
#include "src/application/ports/youtube.h"
#if defined(RADIO_UI_LINUX) && !defined(RADIO_BROWSER_TESTING)
#include "components/browser/pcm_fifo.h"
#endif

void browser_client_direct_video(bool enabled);
enum { BROWSER_FRAME_MAX=4*1024*1024 };
typedef struct {
    pid_t pid;
    int input, output;
    bool active, closing, failed, video_active, stop_signal_sent;
    uint32_t close_at;
    unsigned char header[5];
    size_t header_used, used, length;
    unsigned char *payload;
    unsigned char *frame;
    unsigned char *retired_frame;
    size_t frame_size;
    unsigned frame_width,frame_height;
    bool frame_rgb565;
    uint16_t *frame_pixels[3];
    const unsigned char *display_frame,*display_previous;
    unsigned decode_drops;
    unsigned revision;
    bool youtube_ready;
    youtube_player_state_t youtube_state;
    uint32_t youtube_attempt,frame_attempt;
    char status[256], url[2049];
#if defined(RADIO_UI_LINUX) && !defined(RADIO_BROWSER_TESTING)
    int pcm_fd;
    browser_pcm_path_t pcm_path;
#endif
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
