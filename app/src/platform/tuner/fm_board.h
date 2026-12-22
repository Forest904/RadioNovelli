#ifndef RADIO_FM_BOARD_H
#define RADIO_FM_BOARD_H
#include "src/platform/linux/board_port.h"
#include "src/services/radio/fm_sequence.h"
#include "src/services/protocols/t4b_transaction.h"
typedef struct { board_control_t control; unsigned value; } fm_board_step_t;
typedef struct {
    const fm_board_step_t *steps;
    unsigned count,index;
    uint32_t since;
    bool sent,failed;
    t4b_observer_t observer;
    void *observer_context;
} fm_board_t;
void fm_board_begin(fm_board_t *board,const fm_board_step_t *steps,unsigned count);
fm_operation_result_t fm_board_poll(fm_board_t *board,uint32_t now);
#endif
