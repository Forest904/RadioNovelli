#include "src/application/lifecycle/lifecycle.h"
#include <assert.h>
#include <stdio.h>

int main(void)
{
    life_operation_t op={0};
    assert(life_start(&op,7,2,100,50,true));
    assert(!life_running(&op,6,2));
    assert(life_running(&op,7,2));
    assert(life_stop(&op,7,2) && life_stop(&op,7,2));
    assert(!life_observe(&op,7,1,true,true,true,0));
    assert(!life_deadline(&op,149));
    assert(life_deadline(&op,150));
    assert(op.outcome==LIFE_RELEASE_AND_COMMIT_UNCERTAIN && !life_safe(&op));
    assert(life_error(&op).category==RADIO_COMMIT_AND_RELEASE_UNCERTAIN);
    assert(!life_error(&op).retryable);
    assert(!life_start(&op,8,3,200,10,false));
    assert(life_observe(&op,7,2,true,false,false,0));
    assert(op.outcome==LIFE_RELEASE_AND_COMMIT_UNCERTAIN);
    assert(life_observe(&op,7,2,false,true,false,0));
    assert(op.outcome==LIFE_COMMIT_UNCERTAIN && !life_safe(&op));
    assert(life_observe(&op,7,2,false,false,true,0));
    assert(op.outcome==LIFE_FAILED_RELEASED && life_safe(&op));
    assert(life_error(&op).category==RADIO_TIMEOUT && life_error(&op).retryable);
    assert(life_start(&op,8,3,200,10,false));
    assert(!life_observe(&op,7,2,true,true,true,0));
    assert(life_observe(&op,8,3,true,true,false,5));
    assert(op.outcome==LIFE_FAILED_RELEASED && life_safe(&op));
    assert(life_start(&op,9,4,300,10,false));
    assert(life_observe(&op,9,4,true,true,false,0));
    assert(op.outcome==LIFE_SUCCESS && life_safe(&op));
    puts("PASS: lifecycle generations, idempotent stop, deadlines and independent confirmations");
    return 0;
}
