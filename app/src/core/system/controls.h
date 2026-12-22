#ifndef RADIO_CONTROLS_H
#define RADIO_CONTROLS_H
#include "src/core/system/input.h"
#include "src/core/player/player.h"
typedef enum { CONTROL_AWAKE, CONTROL_STANDBY, CONTROL_SHUTDOWN_PREVIEW } control_power_t;
typedef struct {
    unsigned volume;
    bool muted, volume_visible;
    control_power_t power;
    uint32_t volume_since, revision;
} controls_t;
enum { CONTROL_OVERLAY_MS=1800 };
/* Normalized simulation level, deliberately unrelated to raw hardware gain. */
void controls_init(controls_t *controls);
void controls_apply(controls_t *controls, player_t *player, input_action_t action, int value, uint32_t now);
void controls_tick(controls_t *controls, uint32_t now);
void controls_wake(controls_t *controls);
#endif
