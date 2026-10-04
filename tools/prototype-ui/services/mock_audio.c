#include "services/mock_audio.h"
#include "services/mock_catalog.h"
#include <string.h>
static bool start(void *context, radio_source_t source, unsigned item, uint32_t id, uint32_t now)
{
    mock_audio_t *m = context;
    if(!radio_catalog_item(mock_catalog(),source,item)) return false;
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
audio_port_t mock_audio_port(mock_audio_t *m)
{
    memset(m, 0, sizeof(*m));
    return (audio_port_t){.context=m,.start=start,.stop=stop,.poll=poll};
}
