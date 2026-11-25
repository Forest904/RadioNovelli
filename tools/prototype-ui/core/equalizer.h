#ifndef RADIO_EQUALIZER_H
#define RADIO_EQUALIZER_H
#include <stdint.h>

enum { EQ_BANDS=5 };
typedef enum { EQ_INTERNAL, EQ_WIRED, EQ_BLUETOOTH, EQ_OUTPUT_COUNT } eq_output_t;
typedef struct { int8_t db[EQ_BANDS]; } eq_curve_t;
typedef struct {
    eq_curve_t curve[EQ_OUTPUT_COUNT];
    uint8_t route; /* 0 automatic, 1 internal, 2 Bluetooth */
} eq_preferences_t;
#endif
