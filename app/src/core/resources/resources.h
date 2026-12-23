#ifndef RADIO_RESOURCES_H
#define RADIO_RESOURCES_H
#include <stdbool.h>
#include <stdint.h>

typedef uint32_t resource_mask_t;
enum {
    RESOURCE_TUNER=1u<<0, RESOURCE_AUDIO=1u<<1,
    RESOURCE_CAMERA=1u<<2, RESOURCE_MICROPHONE=1u<<3,
    RESOURCE_NETWORK_CONTROL=1u<<4, RESOURCE_P10=1u<<5,
    RESOURCE_P4=1u<<6, RESOURCE_SD=1u<<7,
    RESOURCE_P4_READ=1u<<8, RESOURCE_DISPLAY_VIDEO=1u<<9
};
typedef enum {
    SERVICE_SCAN, SERVICE_PLAYER, SERVICE_CAMERA, SERVICE_MICROPHONE,
    SERVICE_NETWORK, SERVICE_PREFERENCES, SERVICE_CACHE, SERVICE_GALLERY,
    SERVICE_MIC_ARCHIVE, SERVICE_SD, SERVICE_VIDEO_DISPLAY, SERVICE_COUNT
} resource_service_t;
typedef enum {
    LEASE_FREE, LEASE_PENDING, LEASE_HELD, LEASE_RELEASING, LEASE_UNCERTAIN
} lease_state_t;
typedef enum {
    RESOURCE_GRANTED, RESOURCE_PENDING, RESOURCE_STALE, RESOURCE_SUSPENDED,
    RESOURCE_INVALID
} resource_result_t;
typedef enum {
    RESOURCE_TRACE_GRANTED, RESOURCE_TRACE_RELEASE_REQUESTED,
    RESOURCE_TRACE_RELEASED, RESOURCE_TRACE_UNCERTAIN
} resource_trace_kind_t;
typedef void (*resource_observer_t)(void *,resource_service_t,
                                    resource_trace_kind_t,uint64_t,uint64_t);
typedef void (*resource_decision_observer_t)(void *,resource_service_t,uint64_t,
    resource_result_t,resource_service_t,resource_mask_t,uint64_t);
typedef struct {
    uint64_t token;
    uint64_t generation;
    resource_mask_t mask;
    lease_state_t state;
    bool explicit_intent;
} resource_lease_t;
typedef struct {
    resource_lease_t slots[SERVICE_COUNT];
    uint64_t next_token;
    bool suspended;
    resource_observer_t observer;
    void *observer_context;
    resource_decision_observer_t decision_observer;
    void *decision_context;
} resource_arbiter_t;
typedef struct {
    resource_result_t result;
    uint64_t token;
    resource_service_t blocker;
    resource_mask_t conflict;
} resource_grant_t;
void resources_init(resource_arbiter_t *);
void resources_observe(resource_arbiter_t *,resource_observer_t,void *);
resource_grant_t resources_request(resource_arbiter_t *,resource_service_t,uint64_t generation,
                                   resource_mask_t,bool explicit_intent);
/* The only acquisition permitted after shutdown suspends ordinary requests. */
resource_grant_t resources_final_preferences(resource_arbiter_t *,uint64_t generation);
resource_grant_t resources_retry(resource_arbiter_t *,resource_service_t,uint64_t generation);
bool resources_release_request(resource_arbiter_t *,resource_service_t,uint64_t token);
bool resources_release_confirm(resource_arbiter_t *,resource_service_t,uint64_t token);
bool resources_uncertain(resource_arbiter_t *,resource_service_t,uint64_t token);
void resources_cancel_pending(resource_arbiter_t *,resource_service_t,uint64_t generation);
void resources_suspend(resource_arbiter_t *);
void resources_resume(resource_arbiter_t *);
bool resources_valid(const resource_arbiter_t *,resource_service_t,uint64_t generation,uint64_t token);
resource_mask_t resources_mask(const resource_arbiter_t *,resource_service_t);
resource_service_t resources_blocker(const resource_arbiter_t *,resource_service_t,resource_mask_t);
bool resources_active(const resource_arbiter_t *,resource_service_t);
#endif
