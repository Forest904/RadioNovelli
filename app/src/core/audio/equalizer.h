#ifndef RADIO_EQUALIZER_H
#define RADIO_EQUALIZER_H
#include <stdint.h>

typedef enum { OUTPUT_INTERNAL, OUTPUT_EXTERNAL, OUTPUT_JACK, OUTPUT_BLUETOOTH } output_endpoint_t;
static inline output_endpoint_t output_resolve(unsigned speaker,int jack,int bluetooth)
{
    if(jack) return OUTPUT_JACK;
    if(bluetooth) return OUTPUT_BLUETOOTH;
    return speaker==3?OUTPUT_EXTERNAL:OUTPUT_INTERNAL;
}
typedef enum { EQ_WAITING, EQ_RUNNING, EQ_FAILED } eq_state_t;
enum { EQ_BANDS=5, EQ_GAIN_LIMIT_DB=6 };
static inline int eq_slider_gain(int position) { return position-EQ_GAIN_LIMIT_DB; }
static inline int eq_slider_position(int gain) { return gain+EQ_GAIN_LIMIT_DB; }
typedef enum { EQ_INTERNAL, EQ_WIRED, EQ_BLUETOOTH, EQ_OUTPUT_COUNT } eq_output_t;
typedef struct { int8_t db[EQ_BANDS]; } eq_curve_t;
typedef struct {
    eq_curve_t curve[EQ_OUTPUT_COUNT];
    uint8_t route; /* 3 external speakers; legacy 0, 1 and 2 default to internal */
} eq_preferences_t;
#endif
