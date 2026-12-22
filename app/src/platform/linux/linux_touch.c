#include "src/platform/linux/linux_touch.h"
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

static bool resync(linux_touch_t *s)
{
    struct input_absinfo x,y;
    unsigned char keys[(KEY_MAX+8)/8]={0};
    if(ioctl(s->fd,EVIOCGABS(ABS_X),&x)<0 || ioctl(s->fd,EVIOCGABS(ABS_Y),&y)<0 ||
       ioctl(s->fd,EVIOCGKEY(sizeof(keys)),keys)<0) return false;
    s->x=x.value; s->y=y.value;
    s->pressed=(keys[BTN_TOUCH/8] & (1u<<(BTN_TOUCH%8)))!=0;
    return true;
}

static void read_touch(lv_indev_t *input, lv_indev_data_t *data)
{
    linux_touch_t *s=lv_indev_get_driver_data(input);
    struct input_event e;
    ssize_t bytes;
    while((bytes=read(s->fd,&e,sizeof(e)))==(ssize_t)sizeof(e)) {
        if(e.type==EV_SYN && e.code==SYN_DROPPED) { s->dropped=true; continue; }
        if(e.type==EV_SYN && e.code==SYN_REPORT) {
            if(s->dropped) {
                s->failed=!resync(s);
                s->dropped=false;
                ++s->resyncs;
            }
            ++s->reports;
            /* Deliver each complete report so a queued tap is not swallowed. */
            data->continue_reading=true;
            break;
        }
        if(s->dropped) continue;
        if(e.type==EV_ABS && e.code==ABS_X) s->x=e.value;
        if(e.type==EV_ABS && e.code==ABS_Y) s->y=e.value;
        if(e.type==EV_KEY && e.code==BTN_TOUCH) {
            bool pressed=e.value!=0;
            if(pressed && !s->pressed) {
                ++s->presses;
                if(s->activity) s->activity(s->activity_context);
            }
            if(!pressed && s->pressed) { ++s->releases; s->consume_until_release=false; }
            s->pressed=pressed;
        }
    }
    if(bytes==0 || (bytes<0 && errno!=EAGAIN && errno!=EINTR) ||
       (bytes>0 && bytes!=(ssize_t)sizeof(e))) {
        fprintf(stderr,"Touch stream failed\n"); s->failed=true;
    }
    data->point.x=LV_CLAMP(0,s->x,1023);
    data->point.y=LV_CLAMP(0,s->y,599);
    data->state=s->pressed && !s->failed && !s->consume_until_release?
        LV_INDEV_STATE_PRESSED:LV_INDEV_STATE_RELEASED;
}

bool linux_touch_open(linux_touch_t *s, const char *path, lv_display_t *display)
{
    memset(s,0,sizeof(*s));
    s->fd=open(path,O_RDONLY|O_NONBLOCK|O_CLOEXEC);
    if(s->fd<0) { perror("touch open"); return false; }
    char name[256]={0};
    struct input_absinfo x,y;
    unsigned char keys[(KEY_MAX+8)/8]={0};
    if(ioctl(s->fd,EVIOCGNAME(sizeof(name)),name)<0 || !strstr(name,"ft5x06") ||
       ioctl(s->fd,EVIOCGABS(ABS_X),&x)<0 || ioctl(s->fd,EVIOCGABS(ABS_Y),&y)<0 ||
       x.minimum!=0 || x.maximum!=1023 || y.minimum!=0 || y.maximum!=599 ||
       ioctl(s->fd,EVIOCGBIT(EV_KEY,sizeof(keys)),keys)<0 ||
       !(keys[BTN_TOUCH/8] & (1u<<(BTN_TOUCH%8))) || !resync(s)) {
        fprintf(stderr,"Unsupported touch device: %s\n",name); goto fail;
    }
    s->input=lv_indev_create();
    if(!s->input) goto fail;
    lv_indev_set_type(s->input,LV_INDEV_TYPE_POINTER);
    lv_indev_set_display(s->input,display);
    lv_indev_set_driver_data(s->input,s);
    lv_indev_set_read_cb(s->input,read_touch);
    printf("UI_TOUCH path=%s name=%s axes=0..1023,0..599\n",path,name);
    return true;
fail:
    linux_touch_close(s);
    return false;
}

bool linux_touch_close(linux_touch_t *s)
{
    if(s->input) lv_indev_delete(s->input);
    bool safe=s->fd<0 || close(s->fd)==0;
    s->input=NULL;
    s->fd=-1;
    return safe;
}
