#ifndef RADIO_SDL_CONTROLS_H
#define RADIO_SDL_CONTROLS_H
#include "src/core/system/input.h"
#include <SDL.h>
typedef struct { int kind,value; uint32_t now; } sdl_control_event_t;
typedef struct {
    SDL_mutex *mutex;
    sdl_control_event_t queue[64];
    unsigned count;
    bool overflow;
    input_t *input;
} sdl_controls_t;
bool sdl_controls_init(sdl_controls_t *controls, input_t *input);
/* Called by the SDL event filter; enqueues only, never touches the UI. */
bool sdl_controls_event(sdl_controls_t *controls, const SDL_Event *event);
void sdl_controls_poll(sdl_controls_t *controls);
void sdl_controls_destroy(sdl_controls_t *controls);
#endif
