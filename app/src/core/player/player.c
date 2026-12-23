#include "src/core/player/player.h"
#include <string.h>

static void begin(player_t *p, uint32_t now);
resource_mask_t player_resource_mask(radio_source_t source)
{
    resource_mask_t mask=RESOURCE_AUDIO;
    if(source==RADIO_FM || source==RADIO_DAB) mask|=RESOURCE_TUNER;
    if(source==RADIO_SD) mask|=RESOURCE_SD;
    if(source==RADIO_SD || source==RADIO_CD) mask|=RESOURCE_DISPLAY_VIDEO;
    return mask;
}
static void released(player_t *p, uint32_t now)
{
    if(p->resources && p->lease_token) {
        (void)resources_release_request(p->resources,SERVICE_PLAYER,p->lease_token);
        (void)resources_release_confirm(p->resources,SERVICE_PLAYER,p->lease_token);
        p->lease_token=0;
    }
    if(p->resources && p->lease_waiting) {
        resources_cancel_pending(p->resources,SERVICE_PLAYER,p->request);
        p->lease_waiting=false;
    }
    p->owned=false;
    p->status=p->error==PLAYER_OK?PLAYER_STOPPED:PLAYER_ERROR;
    ++p->revision;
    if(p->queued) begin(p,now);
}
static void release(player_t *p, uint32_t now)
{
    if(!p->owned) { released(p,now); return; }
    if(p->status==PLAYER_STOPPING) return;
    ++p->request;
    p->status=PLAYER_STOPPING; p->since=now; ++p->revision;
    if(p->resources && p->lease_waiting) {
        resources_cancel_pending(p->resources,SERVICE_PLAYER,p->request-1);
        p->lease_waiting=false;
        released(p,now); return;
    }
    if(p->resources && p->lease_token)
        (void)resources_release_request(p->resources,SERVICE_PLAYER,p->lease_token);
    if(p->audio.stop(p->audio.context,p->request)) released(p,now);
}
static void start_audio(player_t *p,uint32_t now)
{
    if(!p->audio.start(p->audio.context,p->source,p->item,p->request,now)) {
        p->error=PLAYER_START_FAILED;
        release(p,now);
    }
}
static void begin(player_t *p, uint32_t now)
{
    p->source=p->next_source; p->item=p->next_item;
    p->fm_frequency=0;
    p->queued=false; p->owned=true; p->error=PLAYER_OK;
    p->status=PLAYER_STARTING; p->since=now;
    p->progress=AUDIO_RELEASED;
    ++p->request; ++p->revision;
    if(p->resources) {
        resource_mask_t mask=player_resource_mask(p->source);
        resource_grant_t grant=resources_request(p->resources,SERVICE_PLAYER,p->request,mask,true);
        if(grant.result!=RESOURCE_GRANTED) {
            p->lease_waiting=grant.result==RESOURCE_PENDING;
            if(!p->lease_waiting) { p->error=PLAYER_START_FAILED; released(p,now); }
            return;
        }
        p->lease_token=grant.token;
    }
    start_audio(p,now);
}
void player_init(player_t *p, audio_port_t audio)
{
    memset(p,0,sizeof(*p)); p->audio=audio; p->status=PLAYER_STOPPED;
}
void player_bind_resources(player_t *p,resource_arbiter_t *resources)
{ p->resources=resources; }
bool player_request(player_t *p, radio_source_t source, unsigned item, uint32_t now)
{
    if(source<RADIO_FM || source>=RADIO_SOURCE_COUNT || p->status==PLAYER_FAULT)
        return false;
    p->next_source=source; p->next_item=item; p->queued=true; p->error=PLAYER_OK;
    if(p->owned) release(p,now); else begin(p,now);
    return p->status!=PLAYER_ERROR && p->status!=PLAYER_FAULT;
}
void player_stop(player_t *p, uint32_t now)
{
    p->queued=false;
    if(p->status==PLAYER_FAULT) return;
    p->error=PLAYER_OK; release(p,now);
}
static void fault(player_t *p)
{
    if(p->resources && p->lease_token)
        (void)resources_uncertain(p->resources,SERVICE_PLAYER,p->lease_token);
    p->status=PLAYER_FAULT; p->error=PLAYER_RELEASE_FAILED;
    p->queued=false; ++p->revision;
}
void player_poll(player_t *p, uint32_t now)
{
    if(p->resources && p->lease_waiting && p->status==PLAYER_STARTING) {
        resource_grant_t grant=resources_retry(p->resources,SERVICE_PLAYER,p->request);
        if(grant.result==RESOURCE_GRANTED) {
            p->lease_waiting=false; p->lease_token=grant.token; p->since=now;
            start_audio(p,now);
        }
    }
    audio_result_t result;
    for(unsigned n=0;n<8 && p->audio.poll(p->audio.context,now,&result);++n) {
        if(result.request!=p->request || !p->owned || p->status==PLAYER_FAULT) continue;
        if(p->status==PLAYER_STOPPING) {
            if(result.event==AUDIO_RELEASED) released(p,now);
            else if(result.event==AUDIO_FAILED) fault(p);
        } else if((result.event==AUDIO_CONNECTED || result.event==AUDIO_BUFFERING) && p->source==RADIO_WEB) {
            p->progress=result.event;
            if(p->status==PLAYER_PLAYING) { p->status=PLAYER_STARTING; p->since=now; }
            ++p->revision;
        } else if(result.event==AUDIO_STARTED && p->status==PLAYER_STARTING) {
            if(p->source==RADIO_FM && p->audio.fm_frequency)
                p->fm_frequency=p->audio.fm_frequency(p->audio.context);
            p->status=PLAYER_PLAYING; ++p->revision;
        } else if(result.event>=AUDIO_WEB_UNREACHABLE && result.event<=AUDIO_WEB_NETWORK) {
            p->error=(player_error_t)(PLAYER_WEB_UNREACHABLE+result.event-AUDIO_WEB_UNREACHABLE);
            p->queued=false; release(p,now);
        } else if(result.event==AUDIO_FAILED || result.event==AUDIO_ENDED) {
            p->error=result.event==AUDIO_ENDED?PLAYER_OK:
                p->status==PLAYER_STARTING?PLAYER_START_FAILED:PLAYER_PLAYBACK_FAILED;
            p->queued=false; release(p,now);
        }
    }
    uint32_t start_limit=p->audio.start_timeout_ms?p->audio.start_timeout_ms:PLAYER_START_TIMEOUT_MS;
    uint32_t release_limit=p->audio.release_timeout_ms?p->audio.release_timeout_ms:PLAYER_RELEASE_TIMEOUT_MS;
    if(p->source==RADIO_CD) {
        if(p->audio.cd_start_timeout_ms) start_limit=p->audio.cd_start_timeout_ms;
        if(p->audio.cd_release_timeout_ms) release_limit=p->audio.cd_release_timeout_ms;
    }
    if(p->status==PLAYER_STARTING && now-p->since>=start_limit) {
        p->error=PLAYER_START_TIMEOUT; p->queued=false; release(p,now);
    } else if(p->status==PLAYER_STOPPING && now-p->since>=release_limit) fault(p);
}
const char *radio_source_name(radio_source_t source)
{
    static const char *const names[]={"FM","DAB","Web","CD","microSD","Browser"};
    return source>=RADIO_FM && source<RADIO_SOURCE_COUNT?names[source]:"";
}
const char *player_status_text(player_status_t status,player_error_t error)
{
    switch(status) {
        case PLAYER_STARTING: return "Avvio...";
        case PLAYER_STOPPING: return "Arresto in corso...";
        case PLAYER_PLAYING: return "In ascolto simulato";
        case PLAYER_FAULT: return "Rilascio non confermato";
        case PLAYER_ERROR: return error==PLAYER_START_TIMEOUT?"Avvio scaduto":"Errore simulato";
        default: return "Nessuna riproduzione";
    }
}
