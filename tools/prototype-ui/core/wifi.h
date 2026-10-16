#ifndef RADIO_WIFI_H
#define RADIO_WIFI_H
#include <stdbool.h>
#include <stddef.h>
enum { WIFI_MAX_NETWORKS=48 };
typedef struct {
    char ssid[33], hex[65], bssid[18];
    int signal;
    bool supported;
} wifi_network_t;
typedef struct {
    wifi_network_t networks[WIFI_MAX_NETWORKS];
    unsigned count;
    bool busy, connected, fault;
    char message[160], address[48], connected_ssid[33];
} wifi_state_t;
typedef enum { WIFI_SCAN, WIFI_CONNECT, WIFI_FORGET, WIFI_STATUS } wifi_action_t;
typedef struct {
    void *context;
    bool (*request)(void *,wifi_action_t,const wifi_network_t *,const char *);
} wifi_port_t;
/* Parse supplicant's escaped SSID format, reject hidden/non-text networks. */
bool wifi_decode_ssid(const char *encoded,wifi_network_t *network);
void wifi_parse_scan(char *text,wifi_state_t *state);
bool wifi_password_valid(const char *password);
bool wifi_config(char *out,size_t size,const wifi_network_t *network,const char *password);
#endif
