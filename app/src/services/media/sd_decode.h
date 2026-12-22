#ifndef RADIO_SD_DECODE_H
#define RADIO_SD_DECODE_H
#include "src/services/media/web_decode.h"
enum { SD_PACKET_INFO=10, SD_PACKET_END=11 };
/* Inherited read-only regular fd; seek measured in 48 kHz output frames. */
int sd_decode(int fd,uint64_t offset_frames);
#endif
