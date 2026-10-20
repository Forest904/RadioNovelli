#include "application/runtime.h"

void app_runtime_init(app_runtime_t *runtime, player_t *player,
                      controls_t *controls, resource_arbiter_t *resources)
{
    runtime->player=player;
    runtime->controls=controls;
    runtime->resources=resources;
}

void app_runtime_step(app_runtime_t *runtime, uint32_t now_ms)
{
    if(runtime->controls->power==CONTROL_AWAKE)
        resources_resume(runtime->resources);
    else if(!runtime->resources->suspended)
        resources_suspend(runtime->resources);
    player_poll(runtime->player,now_ms);
    controls_tick(runtime->controls,now_ms);
}
