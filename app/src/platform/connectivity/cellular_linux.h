#ifndef RADIO_CELLULAR_LINUX_H
#define RADIO_CELLULAR_LINUX_H
#include "src/core/connectivity/cellular.h"
#include "src/platform/connectivity/linux_wifi.h"
enum { CELLULAR_SHUTDOWN_BUDGET_MS = 150000 };
typedef struct {
    cellular_state_t state, result;
    linux_wifi_t *wifi;
    pthread_t thread;
    atomic_bool cancel, done;
    atomic_int progress;
    bool running, owned, pin_attempted, fault, wifi_reset;
    cellular_action_t action;
    char apn[101], pin[9];
    unsigned long long next_status;
} cellular_linux_t;
void cellular_linux_init(cellular_linux_t *,linux_wifi_t *);
cellular_port_t cellular_linux_port(cellular_linux_t *);
wifi_port_t cellular_wifi_port(cellular_linux_t *);
bool cellular_linux_poll(cellular_linux_t *);
bool cellular_linux_close(cellular_linux_t *);
#endif
