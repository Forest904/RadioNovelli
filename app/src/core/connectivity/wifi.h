#ifndef RADIO_WIFI_H
#define RADIO_WIFI_H
#include <stdbool.h>
#include <stddef.h>
enum { WIFI_MAX_NETWORKS=48 };
/* Zero preserves the explicit WPA2 policy of U27 profiles and old fixtures. */
typedef enum { WIFI_WPA2, WIFI_OPEN, WIFI_WPA, WIFI_SAE, WIFI_TRANSITION,
    WIFI_OWE, WIFI_EAP, WIFI_EAP3, WIFI_WEP, WIFI_UNSUPPORTED } wifi_security_t;
typedef enum { WIFI_PEAP, WIFI_TTLS_PAP, WIFI_TTLS_MSCHAP, WIFI_TLS } wifi_eap_t;
enum { WIFI_SECRET_SIZE=129, WIFI_CONFIG_SIZE=4096 };
typedef struct {
    char ssid[33], hex[65], bssid[18];
    int signal;
    bool supported;
    wifi_security_t security;
    bool hidden, tkip, wep_shared;
    unsigned wep_index;
    wifi_eap_t eap;
    char identity[97], anonymous[97], domain[97], certificate[33];
} wifi_network_t;
typedef enum { WIFI_INTERNET_IDLE, WIFI_INTERNET_CHECKING, WIFI_INTERNET_PORTAL,
    WIFI_INTERNET_AVAILABLE, WIFI_INTERNET_UNKNOWN } wifi_internet_t;
#define WIFI_PORTAL_HTTP_URL "http://wifi-check.radionovelli.app/wifi-check"
#define WIFI_PORTAL_HTTPS_URL "https://radio.radionovelli.app/wifi-check"
typedef struct {
    wifi_network_t networks[WIFI_MAX_NETWORKS];
    unsigned count;
    bool busy, connected, fault;
    char message[160], address[48], connected_ssid[33];
    char negotiated[64];
    wifi_internet_t internet;
    unsigned link_generation;
} wifi_state_t;
typedef enum { WIFI_SCAN, WIFI_CONNECT, WIFI_FORGET, WIFI_STATUS, WIFI_CHECK_INTERNET } wifi_action_t;
typedef struct {
    void *context;
    bool (*request)(void *,wifi_action_t,const wifi_network_t *,const char *);
} wifi_port_t;
/* Parse supplicant's escaped SSID format, reject hidden/non-text networks. */
bool wifi_decode_ssid(const char *encoded,wifi_network_t *network);
void wifi_parse_scan(char *text,wifi_state_t *state);
bool wifi_password_valid(const char *password);
bool wifi_config(char *out,size_t size,const wifi_network_t *network,const char *password);
const char *wifi_security_name(wifi_security_t security);
bool wifi_credentials_valid(const wifi_network_t *network,const char *password);
bool wifi_certificate_id_valid(const char *id);
bool wifi_is_enterprise(const wifi_network_t *network);
#endif
