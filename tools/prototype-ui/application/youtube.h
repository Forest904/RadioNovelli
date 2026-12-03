#ifndef RADIO_APPLICATION_YOUTUBE_H
#define RADIO_APPLICATION_YOUTUBE_H
#include <stdbool.h>

enum { YOUTUBE_QUERY_BYTES = 721, YOUTUBE_ID_BYTES = 12 };
/* RADIO_BROWSER item that opens the session's prepared FIFO. */
enum { YOUTUBE_AUDIO_ITEM = 1 };
typedef enum {
    YOUTUBE_IDLE, YOUTUBE_SEARCHING, YOUTUBE_FOUND, YOUTUBE_EMPTY,
    YOUTUBE_OFFLINE, YOUTUBE_LIMITED, YOUTUBE_UNAVAILABLE
} youtube_search_state_t;
typedef struct {
    youtube_search_state_t state;
    char video_id[YOUTUBE_ID_BYTES];
} youtube_search_result_t;
typedef struct {
    void *context;
    bool (*submit)(void *,const char *);
    void (*cancel)(void *);
    youtube_search_result_t (*snapshot)(void *);
} youtube_search_port_t;
typedef enum {
    YOUTUBE_PLAYER_NONE, YOUTUBE_PLAYER_LOADING, YOUTUBE_PLAYER_READY, YOUTUBE_PLAYER_BLOCKED,
    YOUTUBE_PLAYER_PLAYING, YOUTUBE_PLAYER_PAUSED, YOUTUBE_PLAYER_BUFFERING,
    YOUTUBE_PLAYER_ENDED, YOUTUBE_PLAYER_ERROR
} youtube_player_state_t;
#endif
