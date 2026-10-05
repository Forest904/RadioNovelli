#ifndef RADIO_WEB_DECODE_H
#define RADIO_WEB_DECODE_H
#include <stdint.h>
/* Private pipe protocol, same executable/architecture at both ends. */
#define WEB_PACKET_MAGIC 0x55313550u
enum { WEB_PACKET_CONNECTED=1, WEB_PACKET_PCM=2 };
typedef struct { uint32_t magic, kind, rate, frames; } web_packet_t;
int web_decode(const char *url);
#endif
