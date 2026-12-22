#ifndef RADIO_T4B_UART_H
#define RADIO_T4B_UART_H
#include "src/services/protocols/t4b_transaction.h"
typedef struct {
    int fd;
    bool failed;
    bool exclusive,configured;
    uint8_t output[T4B_FRAME_MAX];
    size_t length, sent;
    t4b_transaction_t transaction;
} t4b_uart_t;
bool t4b_uart_open(t4b_uart_t *uart,const char *path);
/* Reserve before GPIO changes; configure at the existing UART startup phase.
 * No termios, flush, RX or TX during acquisition. */
bool t4b_uart_acquire(t4b_uart_t *uart,const char *path);
bool t4b_uart_configure(t4b_uart_t *uart);
void t4b_uart_close(t4b_uart_t *uart);
bool t4b_uart_begin(t4b_uart_t *uart,const t4b_frame_t *command,
                    uint8_t type,uint8_t message,size_t minimum,size_t maximum,
                    uint32_t now,uint32_t timeout);
/* Bounded work: one write and at most four reads per poll. */
void t4b_uart_poll(t4b_uart_t *uart,uint32_t now);
/* Transport cancellation does not prove tuner/audio shutdown. */
void t4b_uart_cancel(t4b_uart_t *uart);
#endif
