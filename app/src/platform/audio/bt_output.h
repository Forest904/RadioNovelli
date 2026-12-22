#ifndef RADIO_BT_OUTPUT_H
#define RADIO_BT_OUTPUT_H
#include <stdbool.h>
#include <stdint.h>
#include <sys/types.h>
#include "src/core/player/media_snapshots.h"

/* Published by the UI thread only after BlueZ link and BlueALSA PCM agree. */
void bt_output_publish(const char *address);
bool bt_output_target(char address[18]);
void bt_output_lock_target(const char *address);
bool bt_output_preferred(char address[18]);
void bt_output_set_state(audio_output_state_t);
audio_output_state_t bt_output_state(void);
typedef struct { int fd; pid_t pid; unsigned rate; char address[18]; uint64_t generation; } bt_output_t;
/* Initialize a stream handle with {.fd=-1}. A closed pipe alone is not release. */
static inline bool bt_output_owned(const bt_output_t *b) { return b->fd>=0 || b->pid>0; }
bool bt_output_idle(void);
bool bt_output_open(bt_output_t *,const char address[18],unsigned rate);
int bt_output_write(bt_output_t *,const int16_t *,unsigned frames,unsigned volume,bool muted);
bool bt_output_close(bt_output_t *);
#endif
