#ifndef RADIO_BROWSER_FRAME_DECODE_H
#define RADIO_BROWSER_FRAME_DECODE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

bool browser_decode_rgb565(const unsigned char *,size_t,unsigned,unsigned,uint16_t *);
#endif
