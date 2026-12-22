#include "src/core/system/input.h"
#include <string.h>
void input_init(input_t *s, input_sink_t sink, void *context)
{
    memset(s,0,sizeof(*s)); s->sink=sink; s->context=context;
}
void input_rotate(input_t *s, input_encoder_t encoder, int delta, uint32_t now)
{
    if(delta && (encoder==INPUT_LEFT || encoder==INPUT_RIGHT))
        s->sink(s->context,encoder==INPUT_LEFT?INPUT_NAVIGATE:INPUT_VOLUME,delta,now);
}
void input_key(input_t *s, input_key_t key, bool pressed, uint32_t now)
{
    if(key<0 || key>=INPUT_KEY_COUNT) return;
    input_press_t *p=&s->keys[key];
    if(p->pressed==pressed) return;
    p->pressed=pressed;
    if(pressed) { p->since=now; p->long_sent=false; return; }
    if(p->long_sent) return;
    input_action_t action=key==INPUT_MUTE_KEY?INPUT_MUTE:
        now-p->since>=INPUT_LONG_MS?INPUT_POWER_LONG:INPUT_POWER_SHORT;
    s->sink(s->context,action,0,now);
}
void input_tick(input_t *s, uint32_t now)
{
    input_press_t *p=&s->keys[INPUT_POWER_KEY];
    if(p->pressed && !p->long_sent && now-p->since>=INPUT_LONG_MS) {
        p->long_sent=true;
        s->sink(s->context,INPUT_POWER_LONG,0,now);
    }
}
void input_cancel(input_t *s) { memset(s->keys,0,sizeof(s->keys)); }
