#include "src/platform/audio/web_audio.h"
#include "src/services/media/web_decode.h"
#include <stdio.h>
#include <string.h>
static bool launch(web_audio_t *a)
{
    const web_station_t *s=a->item==WEB_DIRECTORY_ITEM?NULL:&a->catalog->stations[a->item];
    const char *id=s?s->id:a->directory_station.id;
    const char *url=s?s->url:a->directory_station.url;
    fprintf(stderr,"WEB_START id=%s format=probe output=internal\n",id);
    return web_linux_start(&a->web,url);
}
void web_audio_directory_station(void *context,const web_directory_station_t *station)
{
    web_audio_t *a=context;
    a->directory_station=*station;
}
static bool start(void *context,radio_source_t source,unsigned item,uint32_t request,uint32_t now)
{
    web_audio_t *a=context;
    if(a->selected) return false;
    if(source!=RADIO_WEB) return a->fm.start(a->fm.context,source,item,request,now);
    if(item!=WEB_DIRECTORY_ITEM && (!a->catalog || item>=a->catalog->count)) return false;
    const char *url=item==WEB_DIRECTORY_ITEM?a->directory_station.url:a->catalog->stations[item].url;
    if(strncmp(url,"http://",7) && strncmp(url,"https://",8)) return false;
    if(a->scan && !a->scan->running && a->scan->failed &&
       !atomic_load(&a->scan->released)) return false;
    a->selected=true; a->stopping=false; a->reported=false;
    a->request=request; a->item=item; a->phase=WEB_CONNECTING;
    if(a->scan && a->scan->running) {
        fm_scan_cancel(a->scan); a->deferred=true; return true;
    }
    a->deferred=false;
    if(!launch(a)) { a->selected=false; return false; }
    return true;
}
static bool stop(void *context,uint32_t request)
{
    web_audio_t *a=context;
    if(!a->selected) return a->fm.stop(a->fm.context,request);
    a->request=request; a->stopping=true;
    web_linux_stop(&a->web); return false;
}
static bool poll(void *context,uint32_t now,audio_result_t *result)
{
    web_audio_t *a=context;
    if(!a->selected) return a->fm.poll(a->fm.context,now,result);
    *result=(audio_result_t){a->request,AUDIO_FAILED};
    if(a->deferred) {
        fm_scan_poll(a->scan);
        if(a->scan->running) return false;
        a->deferred=false;
        if(a->stopping) {
            a->selected=false;
            result->event=atomic_load(&a->scan->released)?AUDIO_RELEASED:AUDIO_FAILED;
            return true;
        }
        if(!atomic_load(&a->scan->released) || !launch(a)) {
            a->web.safe=atomic_load(&a->scan->released); a->web.failed=true;
            a->reported=true; return true;
        }
    }
    (void)web_linux_poll(&a->web);
    if(!a->web.running) {
        if(a->stopping) {
            a->selected=false;
            result->event=a->web.safe?AUDIO_RELEASED:AUDIO_FAILED; return true;
        }
        if(!a->reported) {
            int error=atomic_load(&a->web.error);
            if(error>=WEB_ERROR_UNREACHABLE && error<=WEB_ERROR_NETWORK)
                result->event=(audio_event_t)(AUDIO_WEB_UNREACHABLE+error-WEB_ERROR_UNREACHABLE);
            a->reported=true; return true;
        }
        return false;
    }
    if(a->stopping) return false;
    int current=atomic_load(&a->web.phase);
    if(current==a->phase || current==WEB_FAILED) return false;
    a->phase=current;
    result->event=current==WEB_CONNECTED?AUDIO_CONNECTED:
        current==WEB_BUFFERING?AUDIO_BUFFERING:AUDIO_STARTED;
    return true;
}
static unsigned frequency(void *context)
{
    web_audio_t *a=context;
    return a->fm.fm_frequency?a->fm.fm_frequency(a->fm.context):0;
}
audio_port_t web_audio_port(web_audio_t *a,audio_port_t fm,const web_catalog_t *catalog,fm_scan_t *scan)
{
    memset(a,0,sizeof(*a)); web_linux_init(&a->web);
    a->fm=fm; a->catalog=catalog; a->scan=scan;
    audio_port_t port=fm; port.context=a; port.start=start; port.stop=stop; port.poll=poll;
    port.fm_frequency=frequency; return port;
}
void web_audio_controls(web_audio_t *a,unsigned volume,bool muted)
{
    atomic_store(&a->web.volume,volume>100?100:volume);
    atomic_store(&a->web.muted,muted);
}
