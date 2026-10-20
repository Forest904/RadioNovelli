#include "application/runtime.h"
#include "services/mock_audio.h"
#include <assert.h>
#include <stdio.h>

int main(void)
{
    resource_arbiter_t resources;
    mock_audio_t mock={0};
    player_t player;
    controls_t controls;
    app_runtime_t app;
    resources_init(&resources);
    player_init(&player,mock_audio_port(&mock));
    player_bind_resources(&player,&resources);
    controls_init(&controls);
    app_runtime_init(&app,&player,&controls,&resources);
    app_runtime_step(&app,0);
    assert(player.status==PLAYER_STOPPED && mock.starts==0);
    assert(player_request(&player,RADIO_FM,0,10));
    app_runtime_step(&app,260);
    assert(player.status==PLAYER_PLAYING);
    controls_apply(&controls,&player,INPUT_POWER_SHORT,0,300);
    app_runtime_step(&app,300);
    assert(resources.suspended && !player.queued);
    controls_wake(&controls);
    app_runtime_step(&app,600);
    assert(!resources.suspended && mock.starts==1);
    assert(player.status==PLAYER_STOPPED);
    puts("shared application step passed");
    return 0;
}
