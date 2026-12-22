#include "src/services/simulation/mock_audio.h"
#include "src/services/simulation/mock_catalog.h"
#include "src/services/connected/web_directory.h"
#include "src/core/player/fm_request.h"
#include "src/core/player/media_snapshots.h"
#include <string.h>
static bool start(void *context, radio_source_t source, unsigned item, uint32_t id, uint32_t now)
{
    mock_audio_t *m = context;
    if(source==RADIO_FM) {
        unsigned frequency; int direction;
        if(!fm_request_decode(item,&frequency,&direction)) return false;
        if(direction<0) frequency=frequency==FM_MIN_KHZ?FM_MAX_KHZ:frequency-FM_STEP_KHZ;
        if(direction>0) frequency=frequency==FM_MAX_KHZ?FM_MIN_KHZ:frequency+FM_STEP_KHZ;
        m->fm_frequency=frequency;
    } else if(source!=RADIO_BROWSER && !(source==RADIO_CD && cd_is_dvd(item)) &&
              !(source==RADIO_WEB && item==WEB_DIRECTORY_ITEM) &&
              !radio_catalog_item(mock_catalog(),source,item)) return false;
    m->pending = true;
    m->due = now + 250;
    m->request = id;
    ++m->starts;
    return true;
}
static bool stop(void *context, uint32_t request)
{
    mock_audio_t *m = context;
    m->pending = false;
    ++m->stops;
    m->request=request;
    m->releasing=m->release_delay!=0;
    m->release_clock_set=false;
    return !m->releasing;
}
static bool poll(void *context, uint32_t now, audio_result_t *result)
{
    mock_audio_t *m = context;
    if(m->releasing) {
        if(!m->release_clock_set) { m->release_since=now; m->release_clock_set=true; }
        if(now-m->release_since<m->release_delay) return false;
        *result=(audio_result_t){m->request,m->fail_release?AUDIO_FAILED:AUDIO_RELEASED};
        m->releasing=false;
        return true;
    }
    if(!m->pending || (int32_t)(now - m->due) < 0) return false;
    *result = (audio_result_t){m->request, m->fail_next?AUDIO_FAILED:AUDIO_STARTED};
    m->pending = false;
    m->fail_next = false;
    return true;
}
static unsigned frequency(void *context)
{ return ((mock_audio_t *)context)->fm_frequency; }
audio_port_t mock_audio_port(mock_audio_t *m)
{
    memset(m, 0, sizeof(*m));
    return (audio_port_t){.context=m,.start=start,.stop=stop,.poll=poll,.fm_frequency=frequency};
}
