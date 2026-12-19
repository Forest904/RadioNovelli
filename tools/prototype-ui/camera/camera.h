#ifndef RADIO_CAMERA_H
#define RADIO_CAMERA_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#define CAM_WIDTH 640
#define CAM_HEIGHT 480
#define CAM_BYTES (CAM_WIDTH*CAM_HEIGHT*2)
#define CAM_THUMB_W 160
#define CAM_THUMB_H 120
#define CAM_THUMB_BYTES (CAM_THUMB_W*CAM_THUMB_H*2)
#define CAM_PREVIEW_W 320
#define CAM_PREVIEW_H 240
#define CAM_PREVIEW_BYTES (CAM_PREVIEW_W*CAM_PREVIEW_H*2)
#define CAM_MAX 128
#define CAM_QUOTA (256u*1024u*1024u)
#define CAM_PROTOCOL 0x43414d31u
#define CAM_SOCKET "/run/radio4g-camera.sock"
enum { CAM_OFF, CAM_CAPTURE, CAM_SAVE, CAM_READY, CAM_BLOCKED, CAM_FINISHED, CAM_ERROR, CAM_PREVIEW };
enum { CAM_STATUS, CAM_SCENE, CAM_PATTERN, CAM_CANCEL, CAM_FINISH, CAM_LOAD, CAM_DELETE,
       CAM_PREVIEW_START, CAM_PREVIEW_STOP, CAM_PREVIEW_FRAME, CAM_FEATURES, CAM_ROTATE, CAM_THUMB };
#define CAM_PROTOCOL_V2 0x43414d32u
#define CAM_FEATURE_THUMB 0x43415448u
typedef struct {
    uint32_t id, pattern, bytes, width, height;
    uint64_t monotonic_ms;
    char hash[65], first_hash[65], controls[4096];
    char time[64], build[64];
} cam_record_t;
typedef struct {
    uint32_t protocol, revision, state, request, completed, count, used, corrupt;
    uint32_t persistent, selected, safe, error;
    char message[160];
    cam_record_t records[CAM_MAX];
} cam_snapshot_t;
typedef struct { uint32_t protocol, op, id, request; } cam_request_t;
typedef struct { uint16_t full[CAM_WIDTH*CAM_HEIGHT]; uint16_t thumbs[CAM_MAX][CAM_THUMB_W*CAM_THUMB_H];
    uint16_t preview[CAM_PREVIEW_W*CAM_PREVIEW_H];
    uint8_t orientation[CAM_MAX];
    bool advanced_gallery,gallery_loading; } cam_pixels_t;
void cam_preview_convert(const uint8_t *raw,uint16_t *small);
bool cam_convert(const uint8_t *raw,size_t bytes,uint16_t *rgb,unsigned width,unsigned height);
void cam_raw_thumbnail(const uint8_t *raw,uint16_t *thumb);
void cam_thumbnail(const uint16_t *rgb,uint16_t *thumb);
bool cam_gallery_scan(const char *root,cam_snapshot_t *s);
bool cam_gallery_index(const char *root,cam_snapshot_t *s);
bool cam_gallery_verify(const char *root,const cam_record_t *indexed);
bool cam_gallery_thumbnail(const char *root,uint32_t id,uint16_t *thumb);
bool cam_gallery_load(const char *root,uint32_t id,cam_record_t *record,uint16_t *rgb);
bool cam_gallery_save(const char *root,const char *capture,uint32_t id,bool pattern,bool persistent);
bool cam_gallery_index_saved(const char *root,uint32_t id,cam_snapshot_t *s);
unsigned cam_gallery_orientation(const char *root,const cam_record_t *record);
bool cam_gallery_rotate(const char *root,const cam_record_t *record,bool persistent);
bool cam_gallery_delete(const char *root,uint32_t id,bool persistent);
uint64_t cam_now(void);
const char *cam_socket_path(void);
const char *cam_state_path(void);
#endif
