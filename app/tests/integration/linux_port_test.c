/* Exercise the real port with a small fake kernel boundary, never /dev. */
#include "src/platform/linux/linux_display.h"
#include "src/platform/linux/linux_touch.h"
#include "src/ui/input/touch_probe.h"
#include <errno.h>
#include <linux/fb.h>
#include <linux/input.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>
#define CHECK(x) do { if(!(x)) { fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x); exit(1); } } while(0)
enum { STRIDE=2112, FB=701, TOUCH=702 };
static unsigned char framebuffer[STRIDE*600];
static struct input_event events[128];
static unsigned queued, consumed, opened, closed, mapped, unmapped;
static bool bad_mode, bad_touch;
static bool fail_close_touch,fail_unmap;
static int synced_x, synced_y, synced_down;
static int targets, scroll_y;

int __wrap_open(const char *path, int flags, ...)
{
    (void)flags; ++opened;
    CHECK(strcmp(path,"fake-fb")==0 || strcmp(path,"fake-touch")==0);
    return strcmp(path,"fake-fb")==0?FB:TOUCH;
}
int __wrap_close(int fd)
{
    CHECK(fd==FB || fd==TOUCH); ++closed;
    if(fd==TOUCH && fail_close_touch) { errno=EIO; return -1; }
    return 0;
}
void *__wrap_mmap(void *address, size_t length, int protection, int flags, int fd, off_t offset)
{
    (void)address; (void)protection; (void)flags;
    CHECK(fd==FB && length==sizeof(framebuffer) && offset==0); ++mapped;
    return framebuffer;
}
int __wrap_munmap(void *address, size_t length)
{
    CHECK(address==framebuffer && length==sizeof(framebuffer)); ++unmapped;
    if(fail_unmap) { errno=EIO; return -1; }
    return 0;
}
int __wrap_ioctl(int fd, unsigned long request, ...)
{
    va_list args; va_start(args,request); void *value=va_arg(args,void *); va_end(args);
    if(fd==FB && request==FBIOGET_FSCREENINFO) {
        struct fb_fix_screeninfo f={0};
        f.type=FB_TYPE_PACKED_PIXELS; f.visual=FB_VISUAL_TRUECOLOR;
        f.line_length=STRIDE; f.smem_len=sizeof(framebuffer);
        memcpy(value,&f,sizeof(f)); return 0;
    }
    if(fd==FB && request==FBIOGET_VSCREENINFO) {
        struct fb_var_screeninfo v={0};
        v.xres=1024; v.yres=600; v.bits_per_pixel=bad_mode?32:16;
        v.red.offset=11; v.red.length=5; v.green.offset=5; v.green.length=6; v.blue.length=5;
        memcpy(value,&v,sizeof(v)); return 0;
    }
    CHECK(fd==TOUCH);
    if(_IOC_NR(request)==_IOC_NR(EVIOCGNAME(256))) {
        snprintf(value,_IOC_SIZE(request),"%s",bad_touch?"unrelated device":"generic ft5x06 (79)"); return 0;
    }
    if(request==EVIOCGABS(ABS_X) || request==EVIOCGABS(ABS_Y)) {
        bool x=request==EVIOCGABS(ABS_X);
        struct input_absinfo a={0}; a.maximum=x?1023:599; a.value=x?synced_x:synced_y;
        memcpy(value,&a,sizeof(a)); return 0;
    }
    if(_IOC_NR(request)==_IOC_NR(EVIOCGBIT(EV_KEY,1)) || _IOC_NR(request)==_IOC_NR(EVIOCGKEY(1))) {
        memset(value,0,_IOC_SIZE(request));
        if(_IOC_NR(request)==_IOC_NR(EVIOCGBIT(EV_KEY,1)) || synced_down)
            ((unsigned char *)value)[BTN_TOUCH/8]|=1u<<(BTN_TOUCH%8);
        return 0;
    }
    CHECK(false); return -1;
}
ssize_t __wrap_read(int fd, void *buffer, size_t size)
{
    CHECK(fd==TOUCH && size==sizeof(struct input_event));
    if(consumed==queued) { errno=EAGAIN; return -1; }
    memcpy(buffer,&events[consumed++],size); return (ssize_t)size;
}
static void enqueue(unsigned type, unsigned code, int value)
{
    CHECK(queued<128);
    events[queued++]=(struct input_event){.type=type,.code=code,.value=value};
}
static void pointer(int x,int y,bool down)
{
    enqueue(EV_ABS,ABS_X,x); enqueue(EV_ABS,ABS_Y,y);
    enqueue(EV_KEY,BTN_TOUCH,down); enqueue(EV_SYN,SYN_REPORT,0);
}
static void report(const char *event, int value)
{
    if(strcmp(event,"target")==0) targets=value;
    if(strcmp(event,"scroll_y")==0) scroll_y=value;
}
static void save_frame(const char *name)
{
    FILE *file=fopen(name,"wb");
    CHECK(file!=NULL);
    for(unsigned y=0;y<600;++y) CHECK(fwrite(framebuffer+y*STRIDE,1,2048,file)==2048);
    CHECK(fclose(file)==0);
}
int main(void)
{
    lv_init();
    linux_display_t d;
    memset(framebuffer,0xa5,sizeof(framebuffer));
    bad_mode=true;
    CHECK(!linux_display_open(&d,"fake-fb") && mapped==0 && opened==closed);
    bad_mode=false;
    CHECK(linux_display_open(&d,"fake-fb"));
    touch_probe_t probe;
    touch_probe_init(&probe,report);
    lv_refr_now(d.display);
    CHECK(framebuffer[0]!=0xa5);
    CHECK(framebuffer[2048]==0xa5 && framebuffer[STRIDE-1]==0xa5);
    save_frame("u05-touch-probe.rgb565");
    static youtube_surface_t surface;
    d.native=&surface;
    CHECK(linux_display_wayland(&d,true,true));
    CHECK(atomic_load(&surface.owns_display) && atomic_load(&surface.video_visible));
    /* Chromium occupies y >= 120. The native toolbar must survive handoff. */
    for(unsigned y=0;y<YOUTUBE_VIDEO_Y;++y)
        CHECK(!memcmp(surface.pixels+y*YOUTUBE_UI_WIDTH,framebuffer+y*STRIDE,YOUTUBE_UI_WIDTH*2));
    unsigned revision=atomic_load(&surface.revision);
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(d.display);
    CHECK(atomic_load(&surface.revision)>revision && !(atomic_load(&surface.revision)&1u));
    CHECK(linux_display_wayland(&d,true,false));
    CHECK(atomic_load(&surface.owns_display) && !atomic_load(&surface.video_visible));
    atomic_store(&surface.kms,YOUTUBE_KMS_RESTORED);
    CHECK(linux_display_wayland(&d,false,false));
    CHECK(!atomic_load(&surface.owns_display));
    d.native=NULL;
    linux_touch_t t;
    bad_touch=true;
    CHECK(!linux_touch_open(&t,"fake-touch",d.display));
    bad_touch=false;
    CHECK(linux_touch_open(&t,"fake-touch",d.display));
    pointer(80,50,true); pointer(80,50,false);
    lv_indev_read(t.input);
    CHECK(targets==1 && t.presses==1 && t.releases==1 && !t.failed);
    queued=consumed=0;
    /* Slot traffic must not move the kernel's emulated single pointer. */
    enqueue(EV_ABS,ABS_MT_POSITION_X,900); enqueue(EV_ABS,ABS_MT_POSITION_Y,500);
    enqueue(EV_SYN,SYN_REPORT,0);
    lv_indev_read(t.input);
    CHECK(t.x==80 && t.y==50);
    queued=consumed=0;
    synced_x=400; synced_y=300;
    enqueue(EV_SYN,SYN_DROPPED,0); enqueue(EV_ABS,ABS_X,999);
    enqueue(EV_SYN,SYN_REPORT,0);
    lv_indev_read(t.input);
    CHECK(t.resyncs==1 && t.x==400 && t.y==300 && !t.pressed);
    queued=consumed=0;
    pointer(400,420,true); lv_indev_read(t.input);
    for(int y=380;y>=180;y-=40) {
        pointer(400,y,true); lv_indev_read(t.input);
    }
    pointer(400,180,false); lv_indev_read(t.input);
    for(int i=0;i<100;++i) { lv_tick_inc(20); lv_timer_handler(); }
    CHECK(lv_obj_get_scroll_y(probe.list)>0 && scroll_y>0);
    lv_refr_now(d.display);
    save_frame("u05-touch-scroll.rgb565");
    CHECK(linux_touch_close(&t));
    touch_probe_destroy(&probe);
    CHECK(linux_display_close(&d));
    for(size_t i=0;i<sizeof(framebuffer);++i) CHECK(framebuffer[i]==0xa5);
    CHECK(opened==closed && mapped==unmapped);
    CHECK(linux_display_open(&d,"fake-fb"));
    CHECK(linux_touch_open(&t,"fake-touch",d.display));
    fail_close_touch=true;
    CHECK(!linux_touch_close(&t));
    fail_close_touch=false;
    d.native=&surface;
    CHECK(linux_display_wayland(&d,true,false));
    atomic_store(&surface.kms,YOUTUBE_KMS_UNCERTAIN);
    CHECK(!linux_display_wayland(&d,false,false));
    CHECK(d.wayland_release_failed && !linux_display_wayland(&d,true,true));
    d.native=NULL;
    fail_unmap=true;
    CHECK(!linux_display_close(&d));
    fail_unmap=false;
    lv_deinit();
    puts("PASS: RGB565 guard, padded stride, restore, device identity, queued tap, MT isolation, resync, touch scroll, cleanup");
    return 0;
}
