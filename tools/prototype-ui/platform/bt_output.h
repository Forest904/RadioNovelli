#ifndef RADIO_BT_OUTPUT_H
#define RADIO_BT_OUTPUT_H
#include <stdbool.h>
#include <stdint.h>
#include <sys/types.h>

/* Published by the UI thread only after BlueZ link and BlueALSA PCM agree. */
void bt_output_publish(const char *address);
bool bt_output_target(char address[18]);
void bt_output_lock_target(const char *address);
bool bt_output_preferred(char address[18]);
typedef enum { AUDIO_OUTPUT_NONE, AUDIO_OUTPUT_INTERNAL, AUDIO_OUTPUT_BT_WAIT,
    AUDIO_OUTPUT_BT_ACTIVE, AUDIO_OUTPUT_BT_ERROR } audio_output_state_t;
void bt_output_set_state(audio_output_state_t);
audio_output_state_t bt_output_state(void);
typedef struct { int fd; pid_t pid; unsigned rate; char address[18]; } bt_output_t;
bool bt_output_open(bt_output_t *,const char address[18],unsigned rate);
int bt_output_write(bt_output_t *,const int16_t *,unsigned frames,unsigned volume,bool muted);
bool bt_output_close(bt_output_t *);
#endif
