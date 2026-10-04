#ifndef RADIO_FM_LINUX_H
#define RADIO_FM_LINUX_H
#include "platform/fm_board.h"
#include "platform/fm_mixer.h"
#include "platform/t4b_uart.h"
typedef struct {
    fm_sequence_t sequence;
    fm_board_t board;
    fm_board_step_t single;
    fm_mixer_t mixer;
    t4b_uart_t uart;
    unsigned frequency,volume,query;
    unsigned target;
    int search_direction;
    uint32_t query_since;
    bool query_wait;
    bool muted,mixer_failed;
} fm_linux_t;
/* Initializes state only. No hardware access until sequence polling. */
void fm_linux_init(fm_linux_t *fm);
bool fm_linux_start(fm_linux_t *fm,unsigned frequency_khz);
bool fm_linux_search(fm_linux_t *fm,unsigned frequency_khz,int direction);
void fm_linux_stop(fm_linux_t *fm);
void fm_linux_poll(fm_linux_t *fm,uint32_t now);
#endif
