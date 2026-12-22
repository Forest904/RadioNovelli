#ifndef RADIO_FEATURE_PORTS_H
#define RADIO_FEATURE_PORTS_H
#include "src/core/system/system_contract.h"

#include "src/core/system/controls.h"
#include "src/core/resources/resources.h"
#include "src/core/connectivity/bluetooth.h"
#include "src/core/player/media_commands.h"
#include "src/core/player/media_snapshots.h"
#include "src/services/catalogs/sd_catalog_snapshot.h"
#include "src/core/connectivity/wifi.h"
#include "src/core/connectivity/cellular.h"
#include "src/application/playback/coordinator.h"
#include "src/core/system/time_policy.h"
#include "src/application/connectivity/browser_session.h"
#include "src/application/updates/update_status.h"
#include "src/core/preferences/preferences.h"
#include "src/core/preferences/personal.h"
#include "src/services/catalogs/web_catalog.h"
#include "src/services/connected/web_directory.h"
#include "src/services/radio/fm_rds.h"

typedef struct {
    void *context;
    bool (*command)(void *,cd_command_t);
    cd_snapshot_t (*snapshot)(void *);
    bool (*snapshot_try)(void *,cd_snapshot_t *);
} app_cd_port_t;
typedef struct {
    void *context;
    bool (*command)(void *,cd_command_t);
    sd_play_snapshot_t (*snapshot)(void *);
    void (*scan)(void *);
    void (*cancel)(void *);
    bool (*snapshot_try)(void *,sd_play_snapshot_t *);
    void *catalog_context;
    bool (*catalog_snapshot)(void *,sd_snapshot_t *);
    bool (*catalog_page)(void *,unsigned,sd_snapshot_t *,sd_item_t *,unsigned);
} app_sd_port_t;
typedef struct {
    wifi_port_t wifi;
    cellular_port_t cellular;
    void (*jack_change)(int);
    eq_state_t (*eq_state)(void);
    void (*eq_change)(eq_preferences_t);
    void (*display_change)(void *,unsigned,unsigned);
    void *display_context;
    void *connected_context;
    void (*support_enable)(void *,bool);
    bool (*update_request)(void *,update_action_t,const char *);
    bool (*music_request)(void *,radio_source_t);
    bool (*directory_request)(void *,const web_directory_query_t *);
    void (*directory_play)(void *,const web_directory_station_t *);
    void *directory_audio;
    void *art_context;
    const uint8_t *(*station_art)(void *,const char *,const fm_rds_t *,size_t *,unsigned *,unsigned *);
    web_catalog_t *web;
    bool (*web_select)(web_catalog_t *,bool,unsigned);
} app_feature_ports_t;
typedef enum { APP_FEATURE_CELLULAR, APP_FEATURE_DIRECTORY, APP_FEATURE_DIRECTORY_PLAY,
    APP_FEATURE_SUPPORT, APP_FEATURE_UPDATE, APP_FEATURE_MUSIC } app_feature_t;
#endif
