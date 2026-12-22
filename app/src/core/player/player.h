#ifndef RADIO_PLAYER_H
#define RADIO_PLAYER_H
#include <stdbool.h>
#include <stdint.h>
#include "src/core/resources/resources.h"

typedef enum { RADIO_FM, RADIO_DAB, RADIO_WEB, RADIO_CD, RADIO_SD, RADIO_BROWSER, RADIO_SOURCE_COUNT } radio_source_t;
typedef enum { PLAYER_STOPPED, PLAYER_STARTING, PLAYER_PLAYING, PLAYER_ERROR, PLAYER_STOPPING, PLAYER_FAULT } player_status_t;
typedef enum { AUDIO_STARTED, AUDIO_RELEASED, AUDIO_FAILED, AUDIO_ENDED, AUDIO_CONNECTED, AUDIO_BUFFERING,
    AUDIO_WEB_UNREACHABLE, AUDIO_WEB_TLS, AUDIO_WEB_CLOCK, AUDIO_WEB_FORMAT, AUDIO_WEB_NETWORK } audio_event_t;
typedef enum { PLAYER_OK, PLAYER_START_FAILED, PLAYER_START_TIMEOUT, PLAYER_PLAYBACK_FAILED, PLAYER_RELEASE_FAILED,
    PLAYER_WEB_UNREACHABLE, PLAYER_WEB_TLS, PLAYER_WEB_CLOCK, PLAYER_WEB_FORMAT, PLAYER_WEB_NETWORK } player_error_t;
typedef struct { uint32_t request; audio_event_t event; } audio_result_t;
/* Commands return immediately. Only poll reports a confirmed result.
 * The adapter owns its resources; the application owns playback intent. */
typedef struct {
    void *context;
    bool (*start)(void *, radio_source_t, unsigned, uint32_t, uint32_t);
    /* Cancel old work before returning; true confirms full resource release.
     * Otherwise poll must report AUDIO_RELEASED with this new request ID. */
    bool (*stop)(void *, uint32_t);
    bool (*poll)(void *, uint32_t, audio_result_t *);
    /* Zero uses the common default. Hardware adapters can declare the
     * verified maximum for asynchronous startup and safe release. */
    uint32_t start_timeout_ms, release_timeout_ms;
    uint32_t cd_start_timeout_ms, cd_release_timeout_ms;
    /* Confirmed frequency, read only after AUDIO_STARTED. Zero if unavailable. */
    unsigned (*fm_frequency)(void *);
} audio_port_t;
typedef struct {
    audio_port_t audio;
    player_status_t status;
    radio_source_t source;
    unsigned item;
    unsigned fm_frequency;
    uint32_t request, revision;
    uint32_t since;
    bool owned, queued;
    radio_source_t next_source;
    unsigned next_item;
    player_error_t error;
    audio_event_t progress; /* Confirmed Web transport/buffering, not playback intent. */
    resource_arbiter_t *resources;
    uint64_t lease_token;
    bool lease_waiting;
} player_t;
void player_init(player_t *player, audio_port_t audio);
void player_bind_resources(player_t *player,resource_arbiter_t *resources);
resource_mask_t player_resource_mask(radio_source_t source);
bool player_request(player_t *player, radio_source_t source, unsigned item, uint32_t now);
void player_stop(player_t *player, uint32_t now);
void player_poll(player_t *player, uint32_t now);
const char *radio_source_name(radio_source_t source);
const char *player_status_text(player_status_t status,player_error_t error);
enum { PLAYER_START_TIMEOUT_MS=15000, PLAYER_RELEASE_TIMEOUT_MS=5000 };
#endif
