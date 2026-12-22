#ifndef RADIO_LINUX_WIFI_H
#define RADIO_LINUX_WIFI_H
#include "src/core/connectivity/wifi.h"
#include <pthread.h>
#include <stdatomic.h>
#include <sys/types.h>
typedef struct {
    wifi_state_t state,result;
    wifi_network_t network;
    char password[WIFI_SECRET_SIZE];
    pthread_t thread;
    atomic_bool cancel,done;
    bool running,owned,cleanup_failed,resolver_saved,resolver_existed;
    unsigned loaded;
    bool portal_check_pending,forget_pending;
    char bssid[18];
    pid_t supplicant,dhcp;
    wifi_action_t action;
    char resolver[4096];
    size_t resolver_length;
    unsigned long long next_status;
} linux_wifi_t;
void linux_wifi_init(linux_wifi_t *wifi);
bool linux_wifi_autoconnect(linux_wifi_t *wifi);
wifi_port_t linux_wifi_port(linux_wifi_t *wifi);
bool linux_wifi_poll(linux_wifi_t *wifi);
bool linux_wifi_close(linux_wifi_t *wifi);
#endif
