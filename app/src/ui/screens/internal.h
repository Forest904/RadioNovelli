#ifndef RADIO_SCREEN_INTERNAL_H
#define RADIO_SCREEN_INTERNAL_H
#include "src/ui/view.h"
#include "src/core/audio/presets.h"
#include "src/application/persistence/radio_favorites.h"
#include "src/ui/theme/theme.h"
#include "src/ui/screens/personal.h"
#include "src/ui/screens/camera_view.h"
#include "src/ui/screens/microphone_view.h"
#include "src/core/player/fm_request.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { GO_HOME=1, GO_RADIO, GO_MUSIC, GO_SETTINGS, GO_BACK, GO_PLAYING, GO_RESUME,
       STOP, WAKE, EDIT_PASSWORD, FM_DOWN, FM_UP, FM_PLAY, FM_SEEK_DOWN, FM_SEEK_UP,
       FM_RESCAN, FM_MANUAL, DAB_REFRESH=30, DAB_SCAN, DAB_SCAN_CONFIRM, DAB_SCAN_BACK,
       TAB_BASE=20, PLAY_BASE=40, DETAIL_BASE=60,
       WIFI_SEARCH=70, WIFI_REMOVE, WIFI_CONFIRM, WIFI_CANCEL, WIFI_ADD, WIFI_SECURITY,
       WIFI_EAP_METHOD, WIFI_EDIT_SSID, WIFI_IDENTITY, WIFI_ANONYMOUS, WIFI_DOMAIN,
       WIFI_CERTIFICATE, WIFI_SUBMIT, WIFI_EDIT_BACK, WIFI_WEP_AUTH, WIFI_WEP_INDEX, WIFI_CIPHER, WIFI_NET_BASE=100,
       CD_PAUSE=324, CD_RESUME, CD_PREVIOUS,
       CD_NEXT, CD_SEEK_BACK, CD_SEEK_FORWARD, CD_REPEAT, CD_SHUFFLE,
       CD_EJECT, CD_ROW_BASE,
       SD_SCAN=CD_ROW_BASE+CD_MAX_TRACKS, SD_CANCEL, SD_PAUSE, SD_RESUME,
       SD_PREVIOUS, SD_NEXT, SD_SEEK_BACK, SD_SEEK_FORWARD, SD_REPEAT, SD_SHUFFLE,
       SD_ROW_BASE,
       BT_SEARCH=SD_ROW_BASE+SD_MAX_FILES, BT_ASSOCIATE, BT_LINK, BT_UNLINK,
       BT_REMOVE, BT_REMOVE_YES, BT_REMOVE_NO, BT_ABORT, BT_ROW_BASE,
       DISPLAY_TIMEOUT_NEXT=BT_ROW_BASE+BT_MAX_DEVICES, TIME_EDIT, TIME_REFRESH, TIME_ATTEST, TIME_NETWORK, TIME_ZONE_NEXT, CELL_PAGE, CELL_ON, CELL_DATA, CELL_OFF_ACTION, CELL_WIFI_ACTION, CELL_APN_EDIT, CELL_PIN_EDIT, CELL_ABORT, EQ_AUTO, EQ_SPEAKER, EQ_BT, EQ_RESET, EQ_WIRED_PROFILE };
_Static_assert(SD_SCAN>=CD_ROW_BASE+CD_MAX_TRACKS,"SD/CD actions overlap");
enum { RELEASE_CHECK=EQ_WIRED_PROFILE+1, RELEASE_DOWNLOAD, RELEASE_INSTALL, RECOGNIZE_MUSIC, ARTIST_SEARCH, DVD_RETRY, DVD_PLAY, OPEN_UPDATES, WIFI_PORTAL, WIFI_INTERNET_RECHECK, OPEN_YOUTUBE, SUPPORT_TOGGLE };
enum { UPDATES_DETAIL=10, EQUALIZER_DETAIL=11 };
enum { OPEN_EQUALIZER=18200, EQ_VIEW_SPEAKER, EQ_VIEW_WIRED, EQ_VIEW_BLUETOOTH, EQ_COMPARE };

bool screen_view_play(radio_view_t *v,radio_source_t source,unsigned item,uint32_t now);
void screen_on_action(lv_event_t *event);
void screen_btn(lv_obj_t *parent, const char *text, int x, int y, int w, int h, bool active, intptr_t action);
lv_obj_t *screen_state_button(lv_obj_t *parent,const char *text,int x,int y,int w,int h,bool selected,intptr_t action);
void screen_video_touch(lv_event_t *event);
void screen_sd_fill(radio_view_t *v);
void screen_source_page(radio_view_t *v, lv_obj_t *body);
void screen_radio_page(radio_view_t *v,lv_obj_t *body);
lv_obj_t *screen_radio_slider(lv_obj_t *parent,int y,int maximum,int value,
                              lv_event_cb_t changed,radio_view_t *view);
void screen_settings(radio_view_t *v, lv_obj_t *body);
void screen_audio_settings(radio_view_t *v,lv_obj_t *body);
void screen_equalizer_settings(radio_view_t *v,lv_obj_t *body);
void screen_home(lv_obj_t *body,radio_view_t *v);
radio_source_t screen_explored(const radio_view_t *v);
const char *screen_item_name(const radio_view_t *v, radio_source_t source, unsigned index);
#endif
