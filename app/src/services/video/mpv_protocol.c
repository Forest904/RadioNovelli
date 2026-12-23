#include "src/services/video/mpv_protocol.h"
#include <cJSON.h>
#include <stdio.h>
#include <string.h>

static void message(mpv_protocol_t *p,video_session_t *session)
{
    video_snapshot_t *s=&session->snapshot;
    cJSON *root=cJSON_ParseWithLengthOpts(p->line,p->used+1,NULL,true);
    if(!cJSON_IsObject(root)) { cJSON_Delete(root); return; }
    const char *event=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(root,"event"));
    video_event_t e={.id=s->id,.state=s->state};
    if(event) {
        if(!strcmp(event,"file-loaded")) e.observed=VIDEO_OPENED;
        else if(!strcmp(event,"video-reconfig")) e.observed=VIDEO_CONFIGURED;
        else if(!strcmp(event,"playback-restart") && (s->observed&VIDEO_OPENED)) {
            e.observed=VIDEO_RUNNING;
            if(s->state!=VIDEO_PAUSED) e.state=VIDEO_PLAYING;
        }
        if(e.observed) video_observe(session,e);
    } else {
        double id=cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(root,"request_id"));
        const char *status=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(root,"error"));
        if((id==-1 || id==-2) && status && !strcmp(status,"success")) {
            double seconds=cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(root,"data"));
            unsigned *value=id==-1?&s->position_s:&s->duration_s;
            if(seconds>=0 && seconds<UINT32_MAX && *value!=(unsigned)seconds) {
                *value=(unsigned)seconds;
                ++s->revision;
            }
        }
        if(!p->pending || id!=p->pending) { cJSON_Delete(root); return; }
        if(status) {
            p->pending=0;
            if(!strcmp(status,"success")) {
                switch(p->command.action) {
                case VIDEO_PAUSE: e.state=VIDEO_PAUSED; break;
                case VIDEO_RESUME: e.state=VIDEO_PLAYING; break;
                case VIDEO_SHOW: s->controls=true; break;
                case VIDEO_HIDE: s->controls=false; break;
                default: break;
                }
                video_observe(session,e);
            } else p->failed=true;
        }
    }
    cJSON_Delete(root);
}

void mpv_receive(mpv_protocol_t *p,video_session_t *s,const char *bytes,size_t n)
{
    for(size_t i=0;i<n;++i) {
        if(bytes[i]=='\n') {
            p->line[p->used]=0;
            if(!p->overflow && p->used) message(p,s);
            p->overflow=false; p->used=0;
        } else if(!bytes[i] || p->used==sizeof(p->line)-1) p->overflow=true;
        else if(!p->overflow) p->line[p->used++]=bytes[i];
    }
}

int mpv_encode(mpv_protocol_t *p,const video_snapshot_t *s,video_command_t c,char *out,size_t size)
{
    if(p->pending || !video_accepts(s,c)) return -1;
    const char *args;
    char seek[80];
    switch(c.action) {
    case VIDEO_SHOW: args="[\"script-message\",\"controls\",\"on\"]"; break;
    case VIDEO_HIDE: args="[\"script-message\",\"controls\",\"off\"]"; break;
    case VIDEO_PAUSE: args="[\"set_property\",\"pause\",true]"; break;
    case VIDEO_RESUME: args="[\"set_property\",\"pause\",false]"; break;
    case VIDEO_SEEK_BACK: args="[\"seek\",-10]"; break;
    case VIDEO_SEEK_FORWARD: args="[\"seek\",10]"; break;
    case VIDEO_SEEK_PERCENT:
        snprintf(seek,sizeof(seek),"[\"script-message\",\"seek-percent\",\"%u\"]",c.percent);
        args=seek;
        break;
    default: return -1;
    }
    if(!++p->next_id) ++p->next_id;
    int n=snprintf(out,size,"{\"request_id\":%u,\"command\":%s}\n",p->next_id,args);
    if(n<0 || (size_t)n>=size) return -1;
    p->pending=p->next_id; p->command=c;
    return n;
}
