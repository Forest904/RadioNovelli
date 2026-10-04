#ifndef RADIO_INPUT_H
#define RADIO_INPUT_H
#include <stdbool.h>
#include <stdint.h>
typedef enum { INPUT_NAVIGATE, INPUT_VOLUME, INPUT_MUTE, INPUT_POWER_SHORT, INPUT_POWER_LONG } input_action_t;
typedef enum { INPUT_LEFT, INPUT_RIGHT } input_encoder_t;
typedef enum { INPUT_POWER_KEY, INPUT_MUTE_KEY, INPUT_KEY_COUNT } input_key_t;
typedef void (*input_sink_t)(void *context, input_action_t action, int value, uint32_t now);
typedef struct {
    bool pressed, long_sent;
    uint32_t since;
} input_press_t;
typedef struct {
    input_press_t keys[INPUT_KEY_COUNT];
    input_sink_t sink;
    void *context;
} input_t;
enum { INPUT_LONG_MS=2000 };
void input_init(input_t *input, input_sink_t sink, void *context);
void input_rotate(input_t *input, input_encoder_t encoder, int delta, uint32_t now);
void input_key(input_t *input, input_key_t key, bool pressed, uint32_t now);
void input_tick(input_t *input, uint32_t now);
/* Device loss/focus loss cancels a gesture; it never synthesizes a release action. */
void input_cancel(input_t *input);
#endif
