#include "src/platform/simulator/internal.h"

uint64_t simulator_monotonic_us(void)
{
    struct timespec now={0};
    clock_gettime(CLOCK_MONOTONIC,&now);
    return (uint64_t)now.tv_sec*1000000u+(uint64_t)now.tv_nsec/1000u;
}

uint64_t simulator_process_write_bytes(void)
{
#ifdef __linux__
    FILE *io=fopen("/proc/self/io","r");
    if(!io) return UINT64_MAX;
    char line[128];
    uint64_t bytes=UINT64_MAX;
    while(fgets(line,sizeof(line),io)) {
        unsigned long long value;
        if(sscanf(line,"write_bytes: %llu",&value)==1) {
            bytes=(uint64_t)value;
            break;
        }
    }
    fclose(io);
    return bytes;
#else
    return UINT64_MAX;
#endif
}

int simulator_event_filter(void *context, SDL_Event *event)
{
    simulator_t *sim=context;
    /* Keep LVGL objects alive until the owner performs orderly cleanup. */
    if(event->type == SDL_QUIT ||
       (event->type == SDL_WINDOWEVENT && event->window.event == SDL_WINDOWEVENT_CLOSE)) {
        atomic_store(&quit_requested, true);
        return 0;
    }
    return !sdl_controls_event(&sim->keys,event);
}

void simulator_step(simulator_t *sim)
{
    uint64_t began=sim->r06_measuring?simulator_monotonic_us():0;
    lv_timer_handler();
    sdl_controls_poll(&sim->keys);
    input_tick(&sim->input,lv_tick_get());
    radio_view_publish_navigation(&sim->view);
    app_runtime_step(&sim->application,lv_tick_get());
    if(sim->bluetooth_started && bluetooth_poll(&sim->bluetooth) &&
       sim->view.page==PAGE_DETAIL && sim->view.detail==4) sim->view.dirty=true;
    if(sim->bluetooth_started)
        radio_view_network_state(&sim->view,NULL,NULL,&sim->bluetooth.state);
    app_runtime_browser_flow_step(&sim->application,radio_view_browser_environment(&sim->view),lv_tick_get());
    radio_view_refresh(&sim->view);
    if(sim->r06_measuring) {
        uint64_t elapsed=simulator_monotonic_us()-began;
        if(sim->r06_steps<sizeof(sim->r06_step_us)/sizeof(sim->r06_step_us[0]))
            sim->r06_step_us[sim->r06_steps++]=elapsed;
        if(elapsed>sim->r06_step_max_us) sim->r06_step_max_us=elapsed;
    }
    SDL_Delay(5);
}

void simulator_pump(simulator_t *sim, uint32_t milliseconds)
{
    uint32_t start=SDL_GetTicks();
    do { simulator_step(sim); }
    while(!atomic_load(&quit_requested) && SDL_GetTicks()-start < milliseconds);
}

bool simulator_capture(simulator_t *sim, const char *directory, const char *name)
{
    char path[1024];
    if(snprintf(path,sizeof(path),"%s/%s.bmp",directory,name) >= (int)sizeof(path)) return false;
    /* The SDL backbuffer is undefined after RenderPresent. Use LVGL's
     * supported snapshot API to simulator_capture the same software-rendered tree. */
    lv_draw_buf_t *pixels=lv_snapshot_take(sim->view.form.root?sim->view.form.root:sim->view.screen,LV_COLOR_FORMAT_RGB565);
    if(!pixels) return false;
    SDL_Surface *surface=SDL_CreateRGBSurfaceWithFormatFrom(pixels->data,
        (int)pixels->header.w,(int)pixels->header.h,16,
        (int)pixels->header.stride,SDL_PIXELFORMAT_RGB565);
    bool ok=surface && SDL_SaveBMP(surface,path)==0;
    if(surface) SDL_FreeSurface(surface);
    lv_draw_buf_destroy(pixels);
    return ok;
}

void simulator_pointer_event(simulator_t *sim, uint32_t type, int x, int y)
{
    SDL_Event event={0};
    event.type=type;
    event.button.windowID=sim->window_id;
    event.button.button=SDL_BUTTON_LEFT;
    event.button.state=type==SDL_MOUSEBUTTONDOWN?SDL_PRESSED:SDL_RELEASED;
    event.button.x=x;
    event.button.y=y;
    if(SDL_PushEvent(&event)<0) atomic_store(&quit_requested,true);
}

void simulator_click(simulator_t *sim, int x, int y)
{
    simulator_pointer_event(sim,SDL_MOUSEBUTTONDOWN,x,y);
    simulator_pump(sim,35);
    simulator_pointer_event(sim,SDL_MOUSEBUTTONUP,x,y);
    simulator_pump(sim,35);
}

lv_obj_t *simulator_find_label(lv_obj_t *parent,const char *text)
{
    if(lv_obj_check_type(parent,&lv_label_class) && !strcmp(lv_label_get_text(parent),text))
        return parent;
    for(unsigned i=0;i<lv_obj_get_child_count(parent);++i) {
        lv_obj_t *found=simulator_find_label(lv_obj_get_child(parent,(int32_t)i),text);
        if(found) return found;
    }
    return NULL;
}
bool simulator_record_update(void *context,update_action_t action,const char *version)
{
    update_action_t *request=context;
    if(action!=UPDATE_CHECK && strcmp(version,"connected-12")) return false;
    *request=action;
    return true;
}

bool simulator_labels_fit(lv_obj_t *parent)
{
    lv_area_t bounds;
    lv_obj_get_coords(parent,&bounds);
    for(unsigned i=0;i<lv_obj_get_child_count(parent);++i) {
        lv_obj_t *child=lv_obj_get_child(parent,(int32_t)i);
        if(lv_obj_check_type(child,&lv_label_class)) {
            lv_area_t box;
            lv_obj_get_coords(child,&box);
            if(box.x1<bounds.x1 || box.x2>bounds.x2 || box.y1<bounds.y1 || box.y2>bounds.y2) {
                fprintf(stderr,"Clipped label: %s\n",lv_label_get_text(child));
                return false;
            }
        }
        if(!simulator_labels_fit(child)) return false;
    }
    return true;
}
void simulator_key(simulator_t *sim, SDL_Keycode code, bool down)
{
    SDL_Event event={0};
    event.type=down?SDL_KEYDOWN:SDL_KEYUP;
    event.key.windowID=sim->window_id;
    event.key.keysym.sym=code;
    SDL_PushEvent(&event);
    simulator_pump(sim,30);
}

void simulator_drag(simulator_t *sim,int x,int from,int to)
{
    simulator_pointer_event(sim,SDL_MOUSEBUTTONDOWN,x,from); simulator_pump(sim,40);
    int simulator_step=from<to?6:-6;
    for(int y=from;simulator_step>0?y<to:y>to;y+=simulator_step) {
        SDL_Event event={0}; event.type=SDL_MOUSEMOTION;
        event.motion.windowID=sim->window_id;
        event.motion.state=SDL_BUTTON_LMASK;
        event.motion.x=x; event.motion.y=y;
        SDL_PushEvent(&event); simulator_pump(sim,12);
    }
    simulator_pointer_event(sim,SDL_MOUSEBUTTONUP,x,to); simulator_pump(sim,80);
}
