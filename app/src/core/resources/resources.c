#include "src/core/resources/resources.h"
#include <string.h>

/* Physical resources plus the existing conservative scheduling policy. */
static resource_mask_t conflicts(resource_service_t service,resource_mask_t mask)
{
    if(service==SERVICE_SCAN) return mask|RESOURCE_AUDIO|RESOURCE_CAMERA|RESOURCE_MICROPHONE;
    if(service==SERVICE_CAMERA) return mask|RESOURCE_TUNER|RESOURCE_AUDIO|RESOURCE_MICROPHONE;
    if(service==SERVICE_MICROPHONE) return mask|RESOURCE_TUNER|RESOURCE_AUDIO|RESOURCE_CAMERA;
    return mask;
}
static resource_grant_t answer(resource_result_t result,uint64_t token,resource_service_t blocker,resource_mask_t conflict)
{ return (resource_grant_t){result,token,blocker,conflict}; }
void resources_init(resource_arbiter_t *a)
{ memset(a,0,sizeof(*a)); }
void resources_observe(resource_arbiter_t *a,resource_observer_t observer,void *context)
{ a->observer=observer; a->observer_context=context; }
static void trace(resource_arbiter_t *a,resource_service_t service,resource_trace_kind_t kind)
{
    if(a->observer) a->observer(a->observer_context,service,kind,
                                a->slots[service].generation,a->slots[service].token);
}
static resource_grant_t acquire(resource_arbiter_t *a,resource_service_t service)
{
    resource_lease_t *slot=&a->slots[service];
    if(a->suspended) return answer(RESOURCE_SUSPENDED,slot->token,SERVICE_COUNT,0);
    resource_mask_t wanted=conflicts(service,slot->mask);
    for(unsigned i=0;i<SERVICE_COUNT;i++) {
        if(i==(unsigned)service) continue;
        resource_lease_t *other=&a->slots[i];
        if(other->state!=LEASE_HELD && other->state!=LEASE_RELEASING && other->state!=LEASE_UNCERTAIN &&
           !(other->state==LEASE_PENDING && other->explicit_intent &&
             (service==SERVICE_PLAYER || !slot->explicit_intent))) continue;
        resource_mask_t overlap=wanted&conflicts((resource_service_t)i,other->mask);
        if(overlap) {
            return answer(RESOURCE_PENDING,slot->token,(resource_service_t)i,overlap);
        }
    }
    slot->token=++a->next_token;
    if(!slot->token) slot->token=++a->next_token;
    slot->state=LEASE_HELD;
    trace(a,service,RESOURCE_TRACE_GRANTED);
    return answer(RESOURCE_GRANTED,slot->token,SERVICE_COUNT,0);
}
resource_service_t resources_blocker(const resource_arbiter_t *a,resource_service_t service,resource_mask_t mask)
{
    if(service>=SERVICE_COUNT || !mask) return SERVICE_COUNT;
    resource_mask_t wanted=conflicts(service,mask);
    for(unsigned i=0;i<SERVICE_COUNT;i++) {
        if(i==(unsigned)service) continue;
        const resource_lease_t *other=&a->slots[i];
        if(other->state!=LEASE_HELD && other->state!=LEASE_RELEASING &&
           other->state!=LEASE_UNCERTAIN && !(other->state==LEASE_PENDING && other->explicit_intent)) continue;
        if(wanted&conflicts((resource_service_t)i,other->mask)) return (resource_service_t)i;
    }
    return SERVICE_COUNT;
}
bool resources_active(const resource_arbiter_t *a,resource_service_t service)
{ return service<SERVICE_COUNT && a->slots[service].state!=LEASE_FREE; }
static resource_grant_t request_impl(resource_arbiter_t *a,resource_service_t service,uint64_t generation,
                                   resource_mask_t mask,bool explicit_intent)
{
    if(service>=SERVICE_COUNT || !generation || !mask) return answer(RESOURCE_INVALID,0,SERVICE_COUNT,0);
    resource_lease_t *slot=&a->slots[service];
    if(a->suspended) return answer(RESOURCE_SUSPENDED,0,SERVICE_COUNT,0);
    if(slot->state==LEASE_HELD || slot->state==LEASE_RELEASING || slot->state==LEASE_UNCERTAIN) {
        if(slot->generation==generation && slot->mask==mask && slot->state==LEASE_HELD)
            return answer(RESOURCE_GRANTED,slot->token,SERVICE_COUNT,0);
        return answer(RESOURCE_PENDING,slot->token,service,slot->mask);
    }
    if(slot->state==LEASE_PENDING && generation<slot->generation)
        return answer(RESOURCE_STALE,slot->token,service,slot->mask);
    if(slot->state==LEASE_PENDING && generation==slot->generation && slot->explicit_intent && !explicit_intent)
        return answer(RESOURCE_STALE,slot->token,service,slot->mask);
    *slot=(resource_lease_t){.generation=generation,.mask=mask,.state=LEASE_PENDING,
                              .explicit_intent=explicit_intent};
    return acquire(a,service);
}
resource_grant_t resources_final_preferences(resource_arbiter_t *a,uint64_t generation)
{
    if(!a || !a->suspended || !generation)
        return answer(RESOURCE_INVALID,0,SERVICE_COUNT,0);
    for(unsigned i=0;i<SERVICE_COUNT;++i) {
        if(a->slots[i].state!=LEASE_FREE)
            return answer(RESOURCE_PENDING,0,(resource_service_t)i,a->slots[i].mask);
    }
    resource_lease_t *slot=&a->slots[SERVICE_PREFERENCES];
    *slot=(resource_lease_t){.generation=generation,.mask=RESOURCE_P10,
        .state=LEASE_HELD,.explicit_intent=true};
    slot->token=++a->next_token;
    if(!slot->token) slot->token=++a->next_token;
    trace(a,SERVICE_PREFERENCES,RESOURCE_TRACE_GRANTED);
    return answer(RESOURCE_GRANTED,slot->token,SERVICE_COUNT,0);
}
static resource_grant_t retry_impl(resource_arbiter_t *a,resource_service_t service,uint64_t generation)
{
    if(service>=SERVICE_COUNT || a->slots[service].state!=LEASE_PENDING ||
       a->slots[service].generation!=generation) return answer(RESOURCE_STALE,0,SERVICE_COUNT,0);
    return acquire(a,service);
}
static resource_grant_t observed_decision(resource_arbiter_t *a,resource_service_t service,
    uint64_t generation,resource_grant_t grant)
{
    if(grant.result!=RESOURCE_GRANTED && a->decision_observer && service<SERVICE_COUNT)
        a->decision_observer(a->decision_context,service,generation,grant.result,
            grant.blocker,grant.conflict,grant.blocker<SERVICE_COUNT?a->slots[grant.blocker].token:0);
    return grant;
}
resource_grant_t resources_request(resource_arbiter_t *a,resource_service_t service,uint64_t generation,
                                   resource_mask_t mask,bool explicit_intent)
{
    return observed_decision(a,service,generation,request_impl(a,service,generation,mask,explicit_intent));
}
resource_grant_t resources_retry(resource_arbiter_t *a,resource_service_t service,uint64_t generation)
{ return observed_decision(a,service,generation,retry_impl(a,service,generation)); }
bool resources_release_request(resource_arbiter_t *a,resource_service_t service,uint64_t token)
{
    if(service>=SERVICE_COUNT || !token || a->slots[service].token!=token) return false;
    resource_lease_t *slot=&a->slots[service];
    if(slot->state==LEASE_HELD) {
        slot->state=LEASE_RELEASING;
        trace(a,service,RESOURCE_TRACE_RELEASE_REQUESTED);
    }
    return slot->state==LEASE_RELEASING || slot->state==LEASE_UNCERTAIN;
}
bool resources_release_confirm(resource_arbiter_t *a,resource_service_t service,uint64_t token)
{
    if(service>=SERVICE_COUNT || !token || a->slots[service].token!=token) return false;
    resource_lease_t *slot=&a->slots[service];
    if(slot->state!=LEASE_RELEASING && slot->state!=LEASE_UNCERTAIN) return false;
    trace(a,service,RESOURCE_TRACE_RELEASED);
    memset(slot,0,sizeof(*slot)); return true;
}
bool resources_uncertain(resource_arbiter_t *a,resource_service_t service,uint64_t token)
{
    if(service>=SERVICE_COUNT || !token || a->slots[service].token!=token) return false;
    resource_lease_t *slot=&a->slots[service];
    if(slot->state!=LEASE_HELD && slot->state!=LEASE_RELEASING) return false;
    slot->state=LEASE_UNCERTAIN;
    trace(a,service,RESOURCE_TRACE_UNCERTAIN);
    return true;
}
void resources_cancel_pending(resource_arbiter_t *a,resource_service_t service,uint64_t generation)
{
    if(service<SERVICE_COUNT && a->slots[service].state==LEASE_PENDING &&
       a->slots[service].generation==generation) memset(&a->slots[service],0,sizeof(a->slots[service]));
}
void resources_suspend(resource_arbiter_t *a)
{
    a->suspended=true;
    for(unsigned i=0;i<SERVICE_COUNT;i++) if(a->slots[i].state==LEASE_PENDING)
        memset(&a->slots[i],0,sizeof(a->slots[i]));
}
void resources_resume(resource_arbiter_t *a)
{ a->suspended=false; }
bool resources_valid(const resource_arbiter_t *a,resource_service_t service,uint64_t generation,uint64_t token)
{ return service<SERVICE_COUNT && token && a->slots[service].state==LEASE_HELD &&
         a->slots[service].token==token && a->slots[service].generation==generation; }
resource_mask_t resources_mask(const resource_arbiter_t *a,resource_service_t service)
{ return service<SERVICE_COUNT?a->slots[service].mask:0; }
