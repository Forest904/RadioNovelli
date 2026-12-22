#ifndef RADIO_CAMERA_CLIENT_H
#define RADIO_CAMERA_CLIENT_H
#include "components/camera/camera.h"
#include <pthread.h>
typedef struct {
    cam_snapshot_t status;
    cam_pixels_t pixels;
    pthread_t thread;
    pthread_mutex_t mutex;
    cam_snapshot_t pending;
    cam_pixels_t pending_pixels;
    cam_request_t command;
    bool queued, stop, changed, running, pending_gallery;
    uint32_t serial;
    uint32_t acknowledged;
    uint32_t preview_number, pending_preview_number;
} camera_client_t;
camera_client_t *camera_client_start(void);
bool camera_client_command(camera_client_t *c,unsigned op,unsigned id);
bool camera_client_poll(camera_client_t *c);
bool camera_client_busy(const camera_client_t *c);
bool camera_client_command_pending(camera_client_t *c);
bool camera_client_quiesce(camera_client_t *c,bool final);
bool camera_client_close(camera_client_t *c);
#endif
