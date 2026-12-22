#ifndef RADIO_WIFI_PROFILES_H
#define RADIO_WIFI_PROFILES_H
#include "src/core/connectivity/wifi.h"
typedef struct { wifi_network_t network; char password[WIFI_SECRET_SIZE]; } wifi_profile_t;
typedef struct { unsigned count,preferred; wifi_profile_t entries[8]; } wifi_profiles_t;
/* Missing is an empty store; corrupt v2 never falls back to legacy. */
bool wifi_profiles_load(const char *directory,wifi_profiles_t *profiles);
bool wifi_profiles_save(const char *directory,const wifi_profiles_t *profiles);
bool wifi_profiles_put(wifi_profiles_t *profiles,const wifi_network_t *network,const char *password);
bool wifi_profiles_forget(const char *directory,wifi_profiles_t *profiles,const char *ssid_hex);
#endif
