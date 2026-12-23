/* Save and restore the active fbdev scanout on the single LVDS connector. */
#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <xf86drm.h>
#include <xf86drmMode.h>

typedef struct {
    uint32_t connector,crtc,framebuffer,x,y;
    drmModeModeInfo mode;
} scanout_t;

static bool snapshot(int fd,scanout_t *state)
{
    drmModeRes *resources=drmModeGetResources(fd);
    if(!resources) return false;
    unsigned connected=0;
    bool found=false;
    for(int i=0;i<resources->count_connectors;++i) {
        drmModeConnector *connector=drmModeGetConnectorCurrent(fd,resources->connectors[i]);
        if(!connector) continue;
        if(connector->connection==DRM_MODE_CONNECTED) {
            ++connected;
            if(connector->connector_type==DRM_MODE_CONNECTOR_LVDS && connector->encoder_id) {
                drmModeEncoder *encoder=drmModeGetEncoder(fd,connector->encoder_id);
                drmModeCrtc *crtc=encoder?drmModeGetCrtc(fd,encoder->crtc_id):NULL;
                if(crtc && crtc->mode_valid && crtc->buffer_id &&
                   crtc->width==1024 && crtc->height==600) {
                    *state=(scanout_t){connector->connector_id,crtc->crtc_id,crtc->buffer_id,
                        crtc->x,crtc->y,crtc->mode};
                    found=true;
                }
                if(crtc) drmModeFreeCrtc(crtc);
                if(encoder) drmModeFreeEncoder(encoder);
            }
        }
        drmModeFreeConnector(connector);
    }
    drmModeFreeResources(resources);
    return connected==1 && found;
}

static bool same_scanout(const scanout_t *first,const scanout_t *second)
{
    return first->connector==second->connector && first->crtc==second->crtc &&
        first->framebuffer==second->framebuffer && first->x==second->x && first->y==second->y &&
        !memcmp(&first->mode,&second->mode,sizeof(first->mode));
}

int main(int argc,char **argv)
{
    if(argc!=3 || strncmp(argv[2],"/dev/dri/card",13)) return 1;
    int drm=open(argv[2],O_RDWR|O_CLOEXEC|O_NOFOLLOW);
    if(drm<0) return 1;
    const char *path="/run/radio4g-kms-saved";
    scanout_t state={0},current={0};
    bool ok=false;
    if(!strcmp(argv[1],"save")) {
        if(snapshot(drm,&state)) {
            int file=open(path,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC|O_NOFOLLOW,0600);
            if(file>=0) {
                ok=write(file,&state,sizeof(state))==sizeof(state);
                if(close(file)) ok=false;
            }
        }
    } else if(!strcmp(argv[1],"restore")) {
        int file=open(path,O_RDONLY|O_CLOEXEC|O_NOFOLLOW);
        if(file>=0 && read(file,&state,sizeof(state))==sizeof(state)) {
            ok=snapshot(drm,&current) && same_scanout(&state,&current);
            if(!ok && (!drmSetMaster(drm) || drmIsMaster(drm))) {
                ok=!drmModeSetCrtc(drm,state.crtc,state.framebuffer,state.x,state.y,
                       &state.connector,1,&state.mode) &&
                    snapshot(drm,&current) && same_scanout(&state,&current);
            }
        }
        if(file>=0) close(file);
    }
    close(drm);
    return ok?0:1;
}
