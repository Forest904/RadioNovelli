#include "src/platform/simulator/sdl_controls.h"
#include <string.h>
enum { NAV, VOLUME, POWER, MUTE, CANCEL };
bool sdl_controls_init(sdl_controls_t *s, input_t *input)
{
    memset(s,0,sizeof(*s));
    s->input=input; s->mutex=SDL_CreateMutex(); return s->mutex!=NULL;
}
bool sdl_controls_event(sdl_controls_t *s, const SDL_Event *e)
{
    sdl_control_event_t event={.now=SDL_GetTicks()};
    bool consume=true;
    if(e->type==SDL_WINDOWEVENT && e->window.event==SDL_WINDOWEVENT_FOCUS_LOST) {
        event.kind=CANCEL; consume=false;
    } else if(e->type==SDL_KEYDOWN || e->type==SDL_KEYUP) {
        bool down=e->type==SDL_KEYDOWN;
        switch(e->key.keysym.sym) {
            case SDLK_LEFT: case SDLK_RIGHT:
                if(!down) return true;
                event.kind=NAV; event.value=e->key.keysym.sym==SDLK_LEFT?-1:1; break;
            case SDLK_DOWN: case SDLK_UP:
                if(!down) return true;
                event.kind=VOLUME; event.value=e->key.keysym.sym==SDLK_DOWN?-1:1; break;
            case SDLK_SPACE:
                if(e->key.repeat) return true;
                event.kind=POWER; event.value=down; break;
            case SDLK_m:
                if(e->key.repeat) return true;
                event.kind=MUTE; event.value=down; break;
            default: return false;
        }
    } else return false;
    SDL_LockMutex(s->mutex);
    if(s->count<64) s->queue[s->count++]=event;
    else s->overflow=true;
    SDL_UnlockMutex(s->mutex);
    return consume;
}
void sdl_controls_poll(sdl_controls_t *s)
{
    sdl_control_event_t events[64];
    SDL_LockMutex(s->mutex);
    unsigned count=s->count;
    bool overflow=s->overflow;
    memcpy(events,s->queue,count*sizeof(events[0]));
    s->count=0; s->overflow=false;
    SDL_UnlockMutex(s->mutex);
    if(overflow) { input_cancel(s->input); return; }
    for(unsigned i=0;i<count;++i) {
        sdl_control_event_t *e=&events[i];
        switch(e->kind) {
            case NAV: input_rotate(s->input,INPUT_LEFT,e->value,e->now); break;
            case VOLUME: input_rotate(s->input,INPUT_RIGHT,e->value,e->now); break;
            case POWER: input_key(s->input,INPUT_POWER_KEY,e->value!=0,e->now); break;
            case MUTE: input_key(s->input,INPUT_MUTE_KEY,e->value!=0,e->now); break;
            case CANCEL: input_cancel(s->input); break;
        }
    }
}
void sdl_controls_destroy(sdl_controls_t *s)
{
    input_cancel(s->input);
    SDL_DestroyMutex(s->mutex);
    s->mutex=NULL;
}
