#ifndef RADIO_BROWSER_YOUTUBE_DISPLAY_H
#define RADIO_BROWSER_YOUTUBE_DISPLAY_H
#include <stdatomic.h>
#include <stdint.h>

#define YOUTUBE_UI_PATH "/run/radio4g-youtube-ui"
enum {
    YOUTUBE_UI_WIDTH=1024, YOUTUBE_UI_HEIGHT=600,
    YOUTUBE_VIDEO_WIDTH=854, YOUTUBE_VIDEO_HEIGHT=480,
    YOUTUBE_VIDEO_X=(YOUTUBE_UI_WIDTH-YOUTUBE_VIDEO_WIDTH)/2,
    YOUTUBE_VIDEO_Y=YOUTUBE_UI_HEIGHT-YOUTUBE_VIDEO_HEIGHT
};
enum { YOUTUBE_KMS_IDLE, YOUTUBE_KMS_ACQUIRED, YOUTUBE_KMS_RESTORED, YOUTUBE_KMS_UNCERTAIN };

typedef struct {
    atomic_uint revision;
    atomic_uint owns_display;
    atomic_uint video_visible;
    atomic_uint kms;
    uint16_t pixels[YOUTUBE_UI_WIDTH*YOUTUBE_UI_HEIGHT];
} youtube_surface_t;
#endif
