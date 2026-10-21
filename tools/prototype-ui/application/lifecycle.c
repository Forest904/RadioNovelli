#include "application/lifecycle.h"
#include <errno.h>
#include <string.h>

static bool current(const life_operation_t *op,uint64_t id,uint64_t generation)
{ return op && id && op->id==id && op->generation==generation; }
static void settle(life_operation_t *op)
{
    bool release=op->worker_reaped && op->release_confirmed;
    bool commit=!op->commit_required || op->commit_confirmed;
    if(!release && !commit) op->outcome=LIFE_RELEASE_AND_COMMIT_UNCERTAIN;
    else if(!release) op->outcome=LIFE_RELEASE_UNCERTAIN;
    else if(!commit) op->outcome=LIFE_COMMIT_UNCERTAIN;
    else op->outcome=op->error?LIFE_FAILED_RELEASED:LIFE_SUCCESS;
    op->phase=LIFE_TERMINAL;
}
bool life_start(life_operation_t *op,uint64_t id,uint64_t generation,
                uint64_t now_ms,uint64_t budget_ms,bool commit_required)
{
    if(!op || !id || (op->phase!=LIFE_IDLE && !life_safe(op))) return false;
    memset(op,0,sizeof(*op));
    op->id=id; op->generation=generation; op->phase=LIFE_STARTING;
    op->deadline_ms=UINT64_MAX-now_ms<budget_ms?UINT64_MAX:now_ms+budget_ms;
    op->commit_required=commit_required;
    return true;
}
bool life_running(life_operation_t *op,uint64_t id,uint64_t generation)
{
    if(!current(op,id,generation) || op->phase!=LIFE_STARTING) return false;
    op->phase=LIFE_RUNNING; return true;
}
bool life_stop(life_operation_t *op,uint64_t id,uint64_t generation)
{
    if(!current(op,id,generation) || op->phase==LIFE_IDLE ||
       op->phase==LIFE_TERMINAL) return false;
    if(op->phase==LIFE_STOPPING) return true;
    op->phase=LIFE_STOPPING; return true;
}
bool life_observe(life_operation_t *op,uint64_t id,uint64_t generation,
                  bool worker_reaped,bool release_confirmed,
                  bool commit_confirmed,int error)
{
    if(!current(op,id,generation) || op->phase==LIFE_IDLE || life_safe(op)) return false;
    op->worker_reaped|=worker_reaped;
    op->release_confirmed|=release_confirmed;
    op->commit_confirmed|=commit_confirmed;
    if(error && !op->error) op->error=error;
    settle(op); return true;
}
bool life_deadline(life_operation_t *op,uint64_t now_ms)
{
    if(!op || op->phase==LIFE_IDLE || now_ms<op->deadline_ms) return false;
    if(op->phase==LIFE_TERMINAL && life_safe(op)) return false;
    if(!op->error) op->error=ETIMEDOUT;
    settle(op); return true;
}
bool life_safe(const life_operation_t *op)
{ return op && op->phase==LIFE_TERMINAL && op->worker_reaped &&
         op->release_confirmed && (!op->commit_required || op->commit_confirmed); }
