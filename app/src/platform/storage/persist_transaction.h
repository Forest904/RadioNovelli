#ifndef RADIO_PERSIST_TRANSACTION_H
#define RADIO_PERSIST_TRANSACTION_H
#include <stdbool.h>
#include "src/core/system/error.h"

/* A worker finishing does not establish either durable commit or safe release. */
typedef enum {
    PERSIST_PHASE_IDLE, PERSIST_PHASE_LOCKED, PERSIST_PHASE_WRITABLE,
    PERSIST_PHASE_PUBLISHED, PERSIST_PHASE_SYNCED, PERSIST_PHASE_READONLY
} persist_phase_t;
typedef enum {
    PERSIST_ERROR_NONE, PERSIST_ERROR_IDENTITY, PERSIST_ERROR_LOCK,
    PERSIST_ERROR_SPACE, PERSIST_ERROR_IO, PERSIST_ERROR_SYNC,
    PERSIST_ERROR_READONLY
} persist_error_t;
typedef struct {
    persist_phase_t phase;
    persist_error_t error;
    bool commit_confirmed;
    bool release_confirmed;
} persist_result_t;

static inline bool persist_result_success(persist_result_t result)
{ return result.commit_confirmed && result.release_confirmed && result.error==PERSIST_ERROR_NONE; }

static inline radio_error_t persist_error_detail(persist_result_t result)
{
    radio_error_category_t kind=RADIO_OK;
    bool pending=result.phase>=PERSIST_PHASE_PUBLISHED && !result.commit_confirmed &&
        result.error!=PERSIST_ERROR_NONE;
    if(!result.release_confirmed && result.phase>=PERSIST_PHASE_WRITABLE)
        kind=pending?RADIO_COMMIT_AND_RELEASE_UNCERTAIN:RADIO_RELEASE_UNCERTAIN;
    else if(pending) kind=RADIO_COMMIT_UNCERTAIN;
    else if(result.error==PERSIST_ERROR_LOCK) kind=RADIO_UNAVAILABLE;
    else if(result.error==PERSIST_ERROR_IDENTITY) kind=RADIO_INCOMPATIBLE;
    else if(result.error!=PERSIST_ERROR_NONE) kind=RADIO_IO;
    return radio_error(RADIO_STORAGE,kind,result.error,0);
}
#endif
