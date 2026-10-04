#include "platform/fm_board.h"
void fm_board_begin(fm_board_t *b,const fm_board_step_t *steps,unsigned count)
{
    *b=(fm_board_t){.steps=steps,.count=count};
}
fm_operation_result_t fm_board_poll(fm_board_t *b,uint32_t now)
{
    if(b->index==b->count) return b->failed?FM_OP_FAILED:FM_OP_DONE;
    const fm_board_step_t *step=&b->steps[b->index];
    if(!b->sent) {
        b->since=now;
        if(!board_request(step->control,step->value)) {
            b->failed=true; ++b->index; return FM_OP_PENDING;
        }
        b->sent=true;
    }
    unsigned value;
    if(board_read(step->control,&value) && value==step->value) {
        ++b->index; b->sent=false;
    } else if(now-b->since>=100) {
        b->failed=true; ++b->index; b->sent=false;
    }
    return FM_OP_PENDING;
}
