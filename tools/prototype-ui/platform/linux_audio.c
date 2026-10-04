#include "platform/linux_audio.h"
#include "services/mock_catalog.h"
#include <string.h>
static bool start(void *context,radio_source_t source,unsigned item,uint32_t request,uint32_t now)
{
    linux_audio_t *a=context;
    const radio_item_t *entry=radio_catalog_item(mock_catalog(),source,item);
    if(!entry || a->real_fm || a->stopping) return false;
    a->pending=false; a->request=request;
    if(source!=RADIO_FM) return a->mock_port.start(a->mock_port.context,source,item,request,now);
    static const unsigned frequencies[]={87900,87600,99600};
    if(item>=sizeof(frequencies)/sizeof(*frequencies)) return false;
    if(!fm_linux_start(&a->fm,frequencies[item])) return false;
    a->real_fm=true; return true;
}
static bool stop(void *context,uint32_t request)
{
    linux_audio_t *a=context;
    a->request=request; a->pending=false;
    if(!a->real_fm) return a->mock_port.stop(a->mock_port.context,request);
    fm_linux_stop(&a->fm); a->stopping=true;
    return false;
}
static bool poll(void *context,uint32_t now,audio_result_t *result)
{
    linux_audio_t *a=context;
    fm_linux_poll(&a->fm,now);
    if(!a->real_fm) return a->mock_port.poll(a->mock_port.context,now,result);
    if(a->stopping) {
        if(a->fm.sequence.status==FM_SEQUENCE_STOPPED || a->fm.sequence.status==FM_SEQUENCE_ERROR) {
            a->real_fm=a->stopping=false;
            *result=(audio_result_t){a->request,AUDIO_RELEASED}; return true;
        }
        if(a->fm.sequence.status==FM_SEQUENCE_FAULT) {
            a->stopping=false;
            *result=(audio_result_t){a->request,AUDIO_FAILED}; return true;
        }
        return false;
    }
    if(a->fm.sequence.status==FM_SEQUENCE_PLAYING && !a->pending) {
        a->pending=true;
        *result=(audio_result_t){a->request,AUDIO_STARTED}; return true;
    }
    if(a->fm.sequence.status==FM_SEQUENCE_ERROR || a->fm.sequence.status==FM_SEQUENCE_FAULT) {
        *result=(audio_result_t){a->request,AUDIO_FAILED}; return true;
    }
    return false;
}
audio_port_t linux_audio_port(linux_audio_t *a)
{
    memset(a,0,sizeof(*a));
    fm_linux_init(&a->fm);
    a->mock_port=mock_audio_port(&a->mock);
    return (audio_port_t){.context=a,.start=start,.stop=stop,.poll=poll,
        .start_timeout_ms=45000,.release_timeout_ms=8000};
}
bool linux_audio_controls(linux_audio_t *a,unsigned volume,bool muted)
{
    if(volume>100) return false;
    bool changed=a->fm.volume!=volume || a->fm.muted!=muted;
    a->fm.volume=volume; a->fm.muted=muted;
    if(!changed || !a->real_fm || a->fm.sequence.status!=FM_SEQUENCE_PLAYING) return true;
    return fm_mixer_volume(&a->fm.mixer,volume,muted);
}
