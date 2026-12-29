/* Present the app's RGB565 surface inside the video session. */
#define _GNU_SOURCE
#include "youtube_display.h"
#include "xdg-shell-client.h"
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include <wayland-client.h>

enum { PIXEL_BYTES=YOUTUBE_UI_WIDTH*YOUTUBE_UI_HEIGHT*2 };
typedef struct {
    struct wl_buffer *buffer;
    void *pixels;
    bool busy;
} framebuffer_t;
typedef struct {
    struct wl_compositor *compositor;
    struct wl_shm *shm;
    struct xdg_wm_base *wm;
    bool configured,closed;
} controls_t;

static void ping(void *data,struct xdg_wm_base *wm,uint32_t serial)
{ (void)data; xdg_wm_base_pong(wm,serial); }
static const struct xdg_wm_base_listener wm_listener={.ping=ping};

static void global(void *data,struct wl_registry *registry,uint32_t name,
                   const char *interface,uint32_t version)
{
    (void)version;
    controls_t *ui=data;
    if(!strcmp(interface,wl_compositor_interface.name))
        ui->compositor=wl_registry_bind(registry,name,&wl_compositor_interface,1);
    if(!strcmp(interface,wl_shm_interface.name))
        ui->shm=wl_registry_bind(registry,name,&wl_shm_interface,1);
    if(!strcmp(interface,xdg_wm_base_interface.name)) {
        ui->wm=wl_registry_bind(registry,name,&xdg_wm_base_interface,1);
        xdg_wm_base_add_listener(ui->wm,&wm_listener,ui);
    }
}
static void global_removed(void *data,struct wl_registry *registry,uint32_t name)
{ (void)data; (void)registry; (void)name; }
static const struct wl_registry_listener registry_listener={global,global_removed};

static void configured(void *data,struct xdg_surface *surface,uint32_t serial)
{
    controls_t *ui=data;
    xdg_surface_ack_configure(surface,serial);
    ui->configured=true;
}
static const struct xdg_surface_listener surface_listener={.configure=configured};

static void toplevel_configure(void *data,struct xdg_toplevel *top,int32_t width,
                               int32_t height,struct wl_array *state)
{ (void)data; (void)top; (void)width; (void)height; (void)state; }
static void toplevel_close(void *data,struct xdg_toplevel *top)
{ (void)top; ((controls_t *)data)->closed=true; }
static const struct xdg_toplevel_listener top_listener={
    .configure=toplevel_configure,.close=toplevel_close
};

static void released(void *data,struct wl_buffer *buffer)
{ (void)buffer; ((framebuffer_t *)data)->busy=false; }
static const struct wl_buffer_listener buffer_listener={.release=released};

static unsigned present(const youtube_surface_t *shared,struct wl_surface *surface,
                        framebuffer_t buffers[2],unsigned presented)
{
    unsigned revision=atomic_load_explicit(&shared->revision,memory_order_acquire);
    if(revision==presented || revision%2) return presented;
    for(unsigned i=0;i<2;++i) {
        framebuffer_t *buffer=&buffers[i];
        if(buffer->busy) continue;
        memcpy(buffer->pixels,shared->pixels,PIXEL_BYTES);
        atomic_thread_fence(memory_order_acquire);
        if(revision!=atomic_load_explicit(&shared->revision,memory_order_relaxed)) return presented;
        wl_surface_attach(surface,buffer->buffer,0,0);
        wl_surface_damage(surface,0,0,YOUTUBE_UI_WIDTH,YOUTUBE_UI_HEIGHT);
        wl_surface_commit(surface);
        buffer->busy=true;
        return revision;
    }
    return presented;
}

static int startup_error(const char *stage)
{
    fprintf(stderr,"YOUTUBE_CONTROLS stage=%s errno=%d\n",stage,errno);
    return 1;
}

int main(void)
{
    int input=open("/run/radio4g-native-ui",O_RDONLY|O_CLOEXEC|O_NOFOLLOW);
    if(input<0) return startup_error("open_ui");
    const youtube_surface_t *shared=mmap(NULL,sizeof(*shared),PROT_READ,MAP_SHARED,input,0);
    if(shared==MAP_FAILED) return startup_error("map_ui");
    close(input);
    struct wl_display *display=wl_display_connect(NULL);
    if(!display) return startup_error("connect");
    controls_t ui={0};
    struct wl_registry *registry=wl_display_get_registry(display);
    wl_registry_add_listener(registry,&registry_listener,&ui);
    if(wl_display_roundtrip(display)<0) return startup_error("registry");
    if(!ui.compositor || !ui.shm || !ui.wm) {
        fprintf(stderr,"YOUTUBE_CONTROLS compositor=%d shm=%d wm=%d\n",
                !!ui.compositor,!!ui.shm,!!ui.wm);
        return 1;
    }
    struct wl_surface *surface=wl_compositor_create_surface(ui.compositor);
    struct xdg_surface *xdg=xdg_wm_base_get_xdg_surface(ui.wm,surface);
    xdg_surface_add_listener(xdg,&surface_listener,&ui);
    struct xdg_toplevel *top=xdg_surface_get_toplevel(xdg);
    xdg_toplevel_add_listener(top,&top_listener,&ui);
    xdg_toplevel_set_app_id(top,"radio4g-controls");
    wl_surface_commit(surface);
    int fd=memfd_create("radio4g-controls",MFD_CLOEXEC);
    if(fd<0) return startup_error("memfd");
    if(ftruncate(fd,2*PIXEL_BYTES)) return startup_error("resize");
    unsigned char *pixels=mmap(NULL,2*PIXEL_BYTES,PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);
    if(pixels==MAP_FAILED) return startup_error("map_pixels");
    struct wl_shm_pool *pool=wl_shm_create_pool(ui.shm,fd,2*PIXEL_BYTES);
    framebuffer_t buffers[2];
    for(unsigned i=0;i<2;++i) {
        buffers[i]=(framebuffer_t){.buffer=wl_shm_pool_create_buffer(pool,i*PIXEL_BYTES,
            YOUTUBE_UI_WIDTH,YOUTUBE_UI_HEIGHT,2*YOUTUBE_UI_WIDTH,WL_SHM_FORMAT_RGB565),
            .pixels=pixels+i*PIXEL_BYTES};
        wl_buffer_add_listener(buffers[i].buffer,&buffer_listener,&buffers[i]);
    }
    wl_shm_pool_destroy(pool);
    close(fd);
    unsigned presented=~0u;
    struct pollfd event={.fd=wl_display_get_fd(display),.events=POLLIN};
    while(!ui.closed) {
        if(wl_display_dispatch_pending(display)<0) break;
        if(ui.configured) presented=present(shared,surface,buffers,presented);
        event.events=POLLIN;
        if(wl_display_flush(display)<0) {
            if(errno!=EAGAIN) break;
            event.events|=POLLOUT;
        }
        int ready=poll(&event,1,40);
        if(ready<0 && errno!=EINTR) break;
        if(ready>0 && event.revents&(POLLERR|POLLHUP|POLLNVAL)) break;
        if(ready>0 && event.revents&POLLIN && wl_display_dispatch(display)<0) break;
    }
    wl_display_disconnect(display);
    munmap(pixels,2*PIXEL_BYTES);
    munmap((void *)shared,sizeof(*shared));
    return ui.closed?0:1;
}
