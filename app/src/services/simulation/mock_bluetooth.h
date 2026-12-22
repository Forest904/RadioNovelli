#ifndef RADIO_MOCK_BLUETOOTH_H
#define RADIO_MOCK_BLUETOOTH_H
#include "src/core/connectivity/bluetooth.h"
/* Worker-owned model; never accesses the system bus or audio. */
typedef struct { bt_state_t state; } mock_bluetooth_t;
bt_io_t mock_bluetooth_io(mock_bluetooth_t *);
#endif
