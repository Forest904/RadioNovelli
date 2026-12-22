#ifndef RADIO_MUSIC_CLIP_H
#define RADIO_MUSIC_CLIP_H
#include "src/core/player/player.h"
#include <stddef.h>
#include <stdint.h>
enum { MUSIC_WAV_BYTES=44+12*16000*2 };
bool music_clip_begin(radio_source_t source);
void music_clip_cancel(void);
bool music_clip_waiting(radio_source_t source);
void music_search_query(char *query,size_t size,const char *title,const char *artist);
void music_clip_feed(radio_source_t source,const int16_t *stereo,unsigned frames,unsigned rate);
bool music_clip_take(unsigned char *wav);
#endif
