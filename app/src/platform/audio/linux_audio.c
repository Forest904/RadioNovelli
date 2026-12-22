#include "src/platform/audio/linux_audio.h"
#include "src/services/simulation/mock_catalog.h"
#include "src/core/player/fm_request.h"
#include <string.h>
#include <stdio.h>
static bool start(void *context,radio_source_t source,unsigned item,uint32_t request,uint32_t now)
{
    linux_audio_t *a=context;
    const radio_item_t *entry=radio_catalog_item(mock_catalog(),source,item);
    if((source!=RADIO_FM && source!=RADIO_DAB && !entry) ||
       (source==RADIO_DAB && item>=a->dab_count) || a->real_fm || a->stopping) return false;
    a->pending=false; a->request=request;
    a->fm.trace_request=request;
    if(source!=RADIO_FM && source!=RADIO_DAB)
        return a->mock_port.start(a->mock_port.context,source,item,request,now);
    if(source==RADIO_DAB) {
        a->fm.dab_identity_required=a->dab_verified_catalog;
        if(a->dab_verified_catalog) {
            a->fm.dab_expected_total=a->dab_count;
            memcpy(a->fm.dab_expected_info,a->dab_info[item],DAB_INFO_SIZE);
            memcpy(a->fm.dab_expected_name,a->dab_names[item],96);
            memcpy(a->fm.dab_expected_ensemble,a->dab_ensembles[item],64);
        }
        if(a->scan && a->scan->running) {
            fm_scan_cancel(a->scan);
            a->deferred=true;
            a->deferred_frequency=item;
            fprintf(stderr,"DAB_START deferred_scan=1 index=%u\n",item);
        } else {
            if(a->scan && !atomic_load(&a->scan->released)) return false;
            fprintf(stderr,"DAB_START deferred_scan=0 index=%u\n",item);
            if(!fm_linux_start_dab(&a->fm,item)) return false;
        }
        a->active_source=source; a->real_fm=true; return true;
    }
    unsigned frequency; int direction;
    if(!fm_request_decode(item,&frequency,&direction)) return false;
    if(a->scan && a->scan->running) {
        fm_scan_cancel(a->scan);
        a->deferred=true;
        a->deferred_frequency=frequency;
        a->deferred_direction=direction;
    } else {
        if(a->scan && !atomic_load(&a->scan->released)) return false;
        if(!fm_linux_search(&a->fm,frequency,direction)) return false;
    }
    a->active_source=source; a->real_fm=true; return true;
}
static bool stop(void *context,uint32_t request)
{
    linux_audio_t *a=context;
    if(a->real_fm) fprintf(stderr,"TUNER_PLAYER_STOP_REQUEST start_request=%u stop_request=%u source=%u deferred=%u\n",
        a->fm.trace_request,request,a->active_source,a->deferred);
    a->request=request; a->pending=false;
    if(!a->real_fm) return a->mock_port.stop(a->mock_port.context,request);
    if(a->deferred) { a->stopping=true; return false; }
    fm_linux_stop(&a->fm); a->stopping=true;
    return false;
}
static bool poll(void *context,uint32_t now,audio_result_t *result)
{
    linux_audio_t *a=context;
    fm_linux_poll(&a->fm,now);
    if(!a->real_fm) return a->mock_port.poll(a->mock_port.context,now,result);
    if(a->deferred) {
        fm_scan_poll(a->scan);
        if(a->scan->running) return false;
        a->deferred=false;
        if(a->stopping) {
            a->real_fm=a->stopping=false;
            *result=(audio_result_t){a->request,atomic_load(&a->scan->released)?AUDIO_RELEASED:AUDIO_FAILED}; return true;
        }
        /* Scanner outcome belongs to the catalog. Playback needs the tuner
         * worker reaped and hardware released, even after a failed scan. */
        bool safe=atomic_load(&a->scan->released);
        fprintf(stderr,"TUNER_SCAN_RELEASE source=%u safe=%u\n",a->active_source,safe);
        if(!safe || !(a->active_source==RADIO_DAB?
            fm_linux_start_dab(&a->fm,a->deferred_frequency):
            fm_linux_search(&a->fm,a->deferred_frequency,a->deferred_direction))) {
            *result=(audio_result_t){a->request,AUDIO_FAILED}; return true;
        }
    }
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
static unsigned frequency(void *context)
{ return ((linux_audio_t *)context)->fm.frequency; }
audio_port_t linux_audio_port(linux_audio_t *a)
{
    memset(a,0,sizeof(*a));
    fm_linux_init(&a->fm);
    a->mock_port=mock_audio_port(&a->mock);
    return (audio_port_t){.context=a,.start=start,.stop=stop,.poll=poll,
        .start_timeout_ms=100000,.release_timeout_ms=8000,.fm_frequency=frequency};
}
bool linux_audio_controls(linux_audio_t *a,unsigned volume,bool muted)
{
    if(volume>100) return false;
    bool changed=a->fm.volume!=volume || a->fm.muted!=muted;
    a->fm.volume=volume; a->fm.muted=muted;
    if(!a->real_fm || a->stopping || !a->fm.volume_ready ||
       (a->fm.sequence.status!=FM_SEQUENCE_STARTING && a->fm.sequence.status!=FM_SEQUENCE_PLAYING))
        return true;
    if(!changed && a->fm.volume_applied) return true;
    a->fm.volume_applied=a->fm.output_volume?a->fm.output_volume(&a->fm.mixer,a->fm.endpoint,volume,muted):
        fm_mixer_volume(&a->fm.mixer,volume,muted);
    return a->fm.volume_applied;
}
void linux_audio_set_scan(linux_audio_t *a,fm_scan_t *scan)
{ a->scan=scan; }
void linux_audio_set_dab_count(linux_audio_t *a,unsigned count)
{ a->dab_count=count<=64?count:0; }
void linux_audio_set_dab_catalog(linux_audio_t *a,unsigned count,
    const uint8_t info[][DAB_INFO_SIZE],const char names[][96],const char ensembles[][64])
{
    a->dab_count=0;
    a->dab_verified_catalog=true;
    if(count>DAB_SERVICES_MAX) return;
    for(unsigned i=0;i<count;++i) {
        if(!dab_info_valid(info[i],DAB_INFO_SIZE)) return;
        memcpy(a->dab_info[i],info[i],DAB_INFO_SIZE);
        memcpy(a->dab_names[i],names[i],96);
        memcpy(a->dab_ensembles[i],ensembles[i],64);
    }
    a->dab_count=count;
}
