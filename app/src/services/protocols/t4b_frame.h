#ifndef RADIO_T4B_FRAME_H
#define RADIO_T4B_FRAME_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
enum { T4B_PAYLOAD_MAX=512, T4B_FRAME_MAX=519 };
typedef struct {
    uint8_t type, message, serial;
    size_t length;
    uint8_t payload[T4B_PAYLOAD_MAX];
} t4b_frame_t;
typedef struct { uint8_t bytes[T4B_FRAME_MAX]; size_t used; } t4b_parser_t;
size_t t4b_encode(uint8_t *destination,size_t capacity,const t4b_frame_t *frame);
/* Feed one byte at a time; bounded storage, no allocation or I/O. */
bool t4b_feed(t4b_parser_t *parser,uint8_t byte,t4b_frame_t *frame);
bool t4b_matches(const t4b_frame_t *frame,uint8_t serial,uint8_t type,uint8_t message);
#endif
