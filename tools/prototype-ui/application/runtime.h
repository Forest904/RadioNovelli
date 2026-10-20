#ifndef RADIO_APPLICATION_RUNTIME_H
#define RADIO_APPLICATION_RUNTIME_H

#include "core/controls.h"
#include "core/resources.h"

/* The composition root owns these objects during the R03 migration. This
 * application step is shared by Linux and the simulator. The player port can
 * still call an adapter on this thread; R03 must move that work to a runner. */
typedef struct {
    player_t *player;
    controls_t *controls;
    resource_arbiter_t *resources;
} app_runtime_t;

void app_runtime_init(app_runtime_t *runtime, player_t *player,
                      controls_t *controls, resource_arbiter_t *resources);
void app_runtime_step(app_runtime_t *runtime, uint32_t now_ms);

#endif
