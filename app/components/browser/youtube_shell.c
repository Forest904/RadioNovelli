/* Weston 13 shell for one native UI and one Chromium toplevel. */
#include "youtube_display.h"
#include <fcntl.h>
#include <libweston/desktop.h>
#include <libweston/libweston.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

typedef struct {
    struct weston_desktop *desktop;
    struct weston_layer native_layer,video_layer;
    struct weston_view *native,*video;
    struct wl_listener destroy;
    struct wl_event_source *visibility;
    struct wl_protocol_logger *presentation;
    const youtube_surface_t *shared;
} youtube_shell_t;

static void surface_added(struct weston_desktop_surface *surface,void *context)
{
    youtube_shell_t *shell=context;
    struct wl_client *client=weston_desktop_client_get_client(
        weston_desktop_surface_get_client(surface));
    uid_t uid;
    wl_client_get_credentials(client,NULL,&uid,NULL);
    bool native=uid==0;
    struct weston_view **slot=native?&shell->native:&shell->video;
    if((!native && uid!=490) || *slot) {
        weston_desktop_surface_close(surface);
        return;
    }
    struct weston_view *view=weston_desktop_surface_create_view(surface);
    if(!view) return;
    *slot=view;
    weston_desktop_surface_set_user_data(surface,view);
    weston_desktop_surface_set_size(surface,native?YOUTUBE_UI_WIDTH:YOUTUBE_VIDEO_WIDTH,
        native?YOUTUBE_UI_HEIGHT:YOUTUBE_VIDEO_HEIGHT);
    weston_desktop_surface_set_maximized(surface,true);
    weston_desktop_surface_set_activated(surface,true);
}

static void surface_removed(struct weston_desktop_surface *surface,void *context)
{
    youtube_shell_t *shell=context;
    struct weston_view *view=weston_desktop_surface_get_user_data(surface);
    if(!view) return;
    if(view==shell->native) shell->native=NULL;
    if(view==shell->video) shell->video=NULL;
    weston_desktop_surface_unlink_view(view);
    weston_view_destroy(view);
}

static void place_video(youtube_shell_t *shell)
{
    if(!shell->video) return;
    if(weston_view_is_mapped(shell->video)) {
        bool visible=atomic_load_explicit(&shell->shared->video_visible,memory_order_acquire);
        struct weston_layer *layer=visible?&shell->video_layer:&shell->native_layer;
        if(shell->video->layer_link.layer!=layer || (!visible && shell->video->alpha!=0.0f)) {
            weston_view_damage_below(shell->video);
            weston_layer_entry_remove(&shell->video->layer_link);
            weston_layer_entry_insert(&layer->view_list,&shell->video->layer_link);
            shell->video->alpha=visible?1.0f:0.0f;
            weston_view_geometry_dirty(shell->video);
            weston_view_schedule_repaint(shell->video);
        }
    }
}

static int visibility_tick(void *context)
{
    youtube_shell_t *shell=context;
    place_video(shell);
    wl_event_source_timer_update(shell->visibility,40);
    return 0;
}

static void committed(struct weston_desktop_surface *surface,
                      struct weston_coord_surface offset,void *context)
{
    (void)offset;
    youtube_shell_t *shell=context;
    struct weston_view *view=weston_desktop_surface_get_user_data(surface);
    if(!view || view->surface->width==0) return;
    bool native=view==shell->native;
    struct weston_geometry geometry=weston_desktop_surface_get_geometry(surface);
    struct weston_coord_global position={.c={
        (native?0:YOUTUBE_VIDEO_X)-geometry.x,(native?0:YOUTUBE_VIDEO_Y)-geometry.y
    }};
    weston_view_set_position(view,position);
    weston_view_set_mask(view,geometry.x,geometry.y,native?YOUTUBE_UI_WIDTH:YOUTUBE_VIDEO_WIDTH,
        native?YOUTUBE_UI_HEIGHT:YOUTUBE_VIDEO_HEIGHT);
    if(!weston_surface_is_mapped(view->surface)) {
        weston_layer_entry_insert(&shell->native_layer.view_list,&view->layer_link);
        if(!native) view->alpha=0.0f;
        /* Weston 13 maps the surface separately from its shell view.
         * Establish the output before the first repaint and visibility tick. */
        weston_view_update_transform(view);
        view->is_mapped=true;
        weston_surface_map(view->surface);
        weston_desktop_surface_propagate_layer(surface);
    }
    place_video(shell);
}

static void destroy(struct wl_listener *listener,void *data)
{
    (void)data;
    youtube_shell_t *shell=wl_container_of(listener,shell,destroy);
    if(shell->presentation) wl_protocol_logger_destroy(shell->presentation);
    wl_event_source_remove(shell->visibility);
    weston_desktop_destroy(shell->desktop);
    weston_layer_fini(&shell->video_layer);
    weston_layer_fini(&shell->native_layer);
    munmap((void *)shell->shared,sizeof(*shell->shared));
    free(shell);
}

static void presented(void *context,enum wl_protocol_logger_type direction,
                      const struct wl_protocol_logger_message *message)
{
    const youtube_shell_t *shell=context;
    if(direction!=WL_PROTOCOL_LOGGER_EVENT || message->arguments_count!=7 ||
       strcmp(wl_resource_get_class(message->resource),"wp_presentation_feedback") ||
       strcmp(message->message->name,"presented") ||
       !atomic_load_explicit(&shell->shared->video_visible,memory_order_acquire)) return;
    uid_t uid;
    wl_client_get_credentials(wl_resource_get_client(message->resource),NULL,&uid,NULL);
    if(uid!=490) return;
    const union wl_argument *args=message->arguments;
    uint64_t seconds=((uint64_t)args[0].u<<32)|args[1].u;
    uint64_t sequence=((uint64_t)args[4].u<<32)|args[5].u;
    fprintf(stderr,"YOUTUBE_PRESENT seconds=%llu ns=%u refresh_ns=%u sequence=%llu flags=%u\n",
        (unsigned long long)seconds,args[2].u,args[3].u,(unsigned long long)sequence,args[6].u);
}

WL_EXPORT int wet_shell_init(struct weston_compositor *compositor,int *argc,char *argv[])
{
    (void)argc; (void)argv;
    static const struct weston_desktop_api api={
        .struct_size=sizeof(api),.surface_added=surface_added,.surface_removed=surface_removed,
        .committed=committed
    };
    youtube_shell_t *shell=calloc(1,sizeof(*shell));
    if(!shell) return -1;
    int fd=open("/run/radio4g-native-ui",O_RDONLY|O_CLOEXEC|O_NOFOLLOW);
    shell->shared=fd<0?MAP_FAILED:mmap(NULL,sizeof(*shell->shared),PROT_READ,MAP_SHARED,fd,0);
    if(fd>=0) close(fd);
    if(shell->shared==MAP_FAILED) { free(shell); return -1; }
    shell->desktop=weston_desktop_create(compositor,&api,shell);
    shell->visibility=wl_event_loop_add_timer(wl_display_get_event_loop(compositor->wl_display),
        visibility_tick,shell);
    if(!shell->desktop || !shell->visibility) {
        if(shell->visibility) wl_event_source_remove(shell->visibility);
        if(shell->desktop) weston_desktop_destroy(shell->desktop);
        munmap((void *)shell->shared,sizeof(*shell->shared));
        free(shell);
        return -1;
    }
    weston_layer_init(&shell->native_layer,compositor);
    weston_layer_init(&shell->video_layer,compositor);
    weston_layer_set_position(&shell->native_layer,WESTON_LAYER_POSITION_BACKGROUND);
    weston_layer_set_position(&shell->video_layer,WESTON_LAYER_POSITION_NORMAL);
    shell->destroy.notify=destroy;
    wl_signal_add(&compositor->destroy_signal,&shell->destroy);
    if(getenv("RADIO_YOUTUBE_PRESENTATION"))
        shell->presentation=wl_display_add_protocol_logger(compositor->wl_display,presented,shell);
    visibility_tick(shell);
    return 0;
}
