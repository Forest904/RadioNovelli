#ifndef RADIO_WEB_DECODE_H
#define RADIO_WEB_DECODE_H
#include <stdint.h>
/* Private pipe protocol, same executable/architecture at both ends. */
#define WEB_PACKET_MAGIC 0x55313550u
enum { WEB_PACKET_CONNECTED=1, WEB_PACKET_PCM=2, WEB_PACKET_ERROR=3 };
enum { WEB_ERROR_NONE, WEB_ERROR_UNREACHABLE, WEB_ERROR_TLS, WEB_ERROR_CLOCK,
       WEB_ERROR_FORMAT, WEB_ERROR_NETWORK };
enum { WEB_STARTUP_MS=22000, WEB_OPEN_IO_US=18000000, WEB_STREAM_IDLE_MS=8000 };
typedef struct { uint32_t magic, kind, rate, frames; } web_packet_t;
int web_decode(const char *url);
int web_trust_time(const char *epoch);
int web_attest_time_current(void);
int web_attest_network_time_current(void);
#endif
