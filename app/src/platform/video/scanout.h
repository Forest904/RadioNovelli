#ifndef RADIO_VIDEO_SCANOUT_H
#define RADIO_VIDEO_SCANOUT_H
#include <stdbool.h>
#include <stdint.h>
#include <drm/drm.h>
typedef struct {
    int card;
    uint32_t connector;
    struct drm_mode_crtc crtc;
} video_scanout_t;
bool video_scanout_save(video_scanout_t *);
bool video_scanout_restore(const video_scanout_t *);
#endif
