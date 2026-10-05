#ifndef RADIO_BOARD_PORT_H
#define RADIO_BOARD_PORT_H
#include <stdbool.h>
typedef enum {
    BOARD_AMP_POWER, BOARD_AMP_FAULT, BOARD_AMP_UNMUTE,
    BOARD_SPEAKER_L, BOARD_SPEAKER_R, BOARD_TUNER_ENABLE,
    BOARD_TUNER_POWER, BOARD_TUNER_RESET, BOARD_DVD_POWER, BOARD_CONTROL_COUNT
} board_control_t;
/* Readback is kernel-observed GPIO state, not an electrical measurement. */
bool board_observe(const char *snapshot,board_control_t control,unsigned *value);
bool board_read(board_control_t control,unsigned *value);
/* Queue one atomic FIFO command; caller must subsequently confirm readback. */
bool board_request(board_control_t control,unsigned value);
#endif
