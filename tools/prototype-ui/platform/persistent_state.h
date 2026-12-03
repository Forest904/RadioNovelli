#ifndef RADIO_PERSISTENT_STATE_H
#define RADIO_PERSISTENT_STATE_H
#include <stdbool.h>
#include <stddef.h>
#include "core/equalizer.h"
#include <stdint.h>
#include "platform/persist_transaction.h"

/* U27 v1 stores fixed width values. No pointers or native struct layout on disk. */
typedef struct {
    unsigned volume, brightness, timeout_seconds, timezone;
    unsigned last_fm_khz, page, radio_tab, music_tab, focus_fm;
    eq_preferences_t eq;
} radio_preferences_t;
typedef struct {
    char ssid_hex[65];
    char password[64];
} radio_wifi_network_t;
typedef struct {
    uint32_t count, preferred;
    radio_wifi_network_t networks[8];
} radio_wifi_secret_t;
typedef enum {
    PERSIST_READ_VALID, PERSIST_READ_PREVIOUS, PERSIST_READ_MISSING,
    PERSIST_READ_CORRUPT, PERSIST_READ_FUTURE, PERSIST_READ_FOREIGN,
    PERSIST_READ_IO
} persist_read_status_t;
/* The caller owns record names, payload validation and the storage lease. */
persist_read_status_t persist_record_read(const char *directory,const char *name,
                                           unsigned char *body,size_t size);
bool persist_record_write(const char *directory,const char *name,
                          const unsigned char *body,size_t size,bool backup_old);
void radio_preferences_default(radio_preferences_t *value);
persist_read_status_t radio_preferences_load_status(const char *directory,radio_preferences_t *value);
bool radio_preferences_load(const char *directory, radio_preferences_t *value);
bool radio_preferences_save(const char *directory, const radio_preferences_t *value);
bool radio_wifi_secret_load(const char *directory, radio_wifi_secret_t *value);
persist_read_status_t radio_wifi_secret_load_status(const char *directory,radio_wifi_secret_t *value);
bool radio_wifi_secret_save(const char *directory, const radio_wifi_secret_t *value);
bool radio_wifi_secret_forget(const char *directory);
bool radio_wifi_secret_put(radio_wifi_secret_t *value,const char *hex,const char *password);
bool radio_wifi_secret_remove(radio_wifi_secret_t *value,const char *hex);
/* Production commits are limited to the identified p10 and return it to ro. */
bool radio_persist_begin(void);
bool radio_persist_end(void);
void radio_persist_published(bool published);
persist_result_t radio_persist_last_result(void);
/* p4 media transactions; independent of U27 preferences/bonds on p10. */
bool radio_media_begin(void);
bool radio_media_end(void);
/* A published p4 rename without confirmed directory durability bars further writers. */
void radio_media_published(bool confirmed);
bool radio_media_ready(void);
#endif
