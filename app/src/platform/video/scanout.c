#define _GNU_SOURCE
#include "scanout.h"
#include "lvds.h"
#include <fcntl.h>
#include <sys/ioctl.h>
#include <unistd.h>

/* The owner keeps the snapshot in worker memory. Drop the DRM fd before
 * launching mpv so the new process can acquire master. */
static int open_card(int card)
{
    char path[40];
    snprintf(path,sizeof(path),"/dev/dri/card%d",card);
    return open(path,O_RDWR|O_CLOEXEC|O_NOFOLLOW);
}
static bool read_scanout(int fd,video_scanout_t *out)
{
    uint32_t ids[32];
    struct drm_mode_card_res res={.connector_id_ptr=(uintptr_t)ids,.count_connectors=32};
    if(ioctl(fd,DRM_IOCTL_MODE_GETRESOURCES,&res)<0 || res.count_connectors>32) return false;
    bool found=false;
    for(unsigned i=0;i<res.count_connectors;i++) {
        struct drm_mode_modeinfo mode;
        struct drm_mode_get_connector con={.connector_id=ids[i],.count_modes=1,.modes_ptr=(uintptr_t)&mode};
        if(ioctl(fd,DRM_IOCTL_MODE_GETCONNECTOR,&con)<0) return false;
        if(con.connection!=1) continue;
        if(found || con.connector_type!=DRM_MODE_CONNECTOR_LVDS || !con.encoder_id) return false;
        struct drm_mode_get_encoder encoder={.encoder_id=con.encoder_id};
        if(ioctl(fd,DRM_IOCTL_MODE_GETENCODER,&encoder)<0) return false;
        struct drm_mode_crtc crtc={.crtc_id=encoder.crtc_id};
        if(ioctl(fd,DRM_IOCTL_MODE_GETCRTC,&crtc)<0 || !crtc.mode_valid || !crtc.fb_id ||
           crtc.mode.hdisplay!=1024 || crtc.mode.vdisplay!=600) return false;
        out->crtc=crtc; out->connector=ids[i]; found=true;
    }
    return found;
}
bool video_scanout_save(video_scanout_t *s)
{
    s->card=video_lvds_card();
    if(s->card<0) return false;
    int fd=open_card(s->card);
    if(fd<0) return false;
    bool ok=read_scanout(fd,s);
    return close(fd)==0 && ok;
}
static bool matches(int fd,const video_scanout_t *s)
{
    video_scanout_t cur={0};
    return read_scanout(fd,&cur) && cur.connector==s->connector && cur.crtc.crtc_id==s->crtc.crtc_id &&
        cur.crtc.fb_id==s->crtc.fb_id && cur.crtc.x==s->crtc.x && cur.crtc.y==s->crtc.y &&
        !memcmp(&cur.crtc.mode,&s->crtc.mode,sizeof(s->crtc.mode));
}
bool video_scanout_restore(const video_scanout_t *s)
{
    if(!s->connector || s->card!=video_lvds_card()) return false;
    int fd=open_card(s->card);
    if(fd<0) return false;
    bool ok=matches(fd,s);
    if(!ok && ioctl(fd,DRM_IOCTL_SET_MASTER,0)==0) {
        struct drm_mode_crtc crtc=s->crtc;
        crtc.set_connectors_ptr=(uintptr_t)&s->connector;
        crtc.count_connectors=1;
        ok=ioctl(fd,DRM_IOCTL_MODE_SETCRTC,&crtc)==0 && matches(fd,s);
    }
    return close(fd)==0 && ok;
}
