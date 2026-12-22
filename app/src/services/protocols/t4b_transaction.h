#ifndef RADIO_T4B_TRANSACTION_H
#define RADIO_T4B_TRANSACTION_H
#include "src/services/protocols/t4b_frame.h"
typedef enum { T4B_IDLE, T4B_WAITING, T4B_DONE, T4B_NAK, T4B_TIMEOUT } t4b_status_t;
/* Optional observer; no protocol policy or I/O in the callback. */
typedef void (*t4b_observer_t)(void *,const char *,long,long,long,const void *,size_t);
typedef struct {
    t4b_status_t status;
    uint8_t next_serial, serial, reply_type, reply_message;
    uint32_t since, timeout;
    size_t minimum, maximum;
    t4b_parser_t parser;
    t4b_frame_t reply;
    t4b_observer_t observer;
    void *observer_context;
} t4b_transaction_t;
/* One outstanding command. Caller transmits returned bytes using nonblocking I/O.
 * Deadline includes transmission. Cancel also discards partial receive state.
 * UART owner must flush/drain on reset; 8-bit serial wrap is not a generation ID. */
size_t t4b_begin(t4b_transaction_t *transaction,const t4b_frame_t *command,
                 uint8_t reply_type,uint8_t reply_message,size_t minimum,size_t maximum,
                 uint32_t now,uint32_t timeout,uint8_t *output,size_t capacity);
void t4b_receive(t4b_transaction_t *transaction,const uint8_t *bytes,size_t length,uint32_t now);
void t4b_tick(t4b_transaction_t *transaction,uint32_t now);
void t4b_cancel(t4b_transaction_t *transaction);
#endif
