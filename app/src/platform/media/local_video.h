#ifndef RADIO_LOCAL_VIDEO_H
#define RADIO_LOCAL_VIDEO_H

/* The DVD probe uses exit codes 101..199 for title numbers 1..99. */
enum { LOCAL_VIDEO_RUNTIME_MISSING=200, LOCAL_VIDEO_SETUP_FAILED=201 };

typedef enum { LOCAL_FILE, LOCAL_DVD_PROBE, LOCAL_DVD_PLAY } local_video_mode_t;
typedef struct { local_video_mode_t mode; unsigned title; } local_video_request_t;
int local_video_exec(int input,const char *offset,local_video_request_t request);

#endif
