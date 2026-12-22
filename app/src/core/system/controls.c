#include "src/core/system/controls.h"
#include <string.h>
void controls_init(controls_t *c)
{
    memset(c,0,sizeof(*c)); c->volume=25;
}
void controls_wake(controls_t *c)
{
    if(c->power==CONTROL_STANDBY) { c->power=CONTROL_AWAKE; ++c->revision; }
}
void controls_apply(controls_t *c, player_t *p, input_action_t action, int value, uint32_t now)
{
    if(action==INPUT_POWER_SHORT) {
        if(c->power!=CONTROL_AWAKE) { controls_wake(c); return; }
        c->power=CONTROL_STANDBY;
    } else if(action==INPUT_POWER_LONG) c->power=CONTROL_SHUTDOWN_PREVIEW;
    else if(c->power==CONTROL_AWAKE && (action==INPUT_VOLUME || action==INPUT_MUTE)) {
        if(action==INPUT_VOLUME) {
            int64_t next=(int64_t)c->volume+value;
            c->volume=(unsigned)(next<0?0:next>100?100:next);
        } else c->muted=!c->muted;
        c->volume_since=now;
        c->volume_visible=true;
        ++c->revision;
        return;
    } else return;
    player_stop(p,now);
    c->volume_visible=false;
    ++c->revision;
}
void controls_tick(controls_t *c, uint32_t now)
{
    if(c->volume_visible && now-c->volume_since>=CONTROL_OVERLAY_MS) {
        c->volume_visible=false; ++c->revision;
    }
}
