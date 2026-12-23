#ifndef RADIO_VIDEO_LVDS_H
#define RADIO_VIDEO_LVDS_H
#include <stdio.h>
#include <string.h>
/* Also built into the standalone browser launcher. Never assume card0. */
static inline int video_lvds_card(void)
{
    int card=-1;
    for(int i=0;i<16;++i) {
        char path[80],line[32];
        snprintf(path,sizeof(path),"/sys/class/drm/card%d-LVDS-1/status",i);
        FILE *f=fopen(path,"r");
        if(!f) continue;
        int connected=fgets(line,sizeof(line),f) && !strcmp(line,"connected\n");
        fclose(f);
        if(connected) {
            if(card>=0) return -1;
            card=i;
        }
    }
    return card;
}
#endif
