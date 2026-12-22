#ifndef RADIO_WEB_AUDIO_H
#define RADIO_WEB_AUDIO_H
#include "src/platform/audio/web_linux.h"
#include "src/platform/tuner/fm_scan.h"
#include "src/services/catalogs/web_catalog.h"
#include "src/services/connected/web_directory.h"
#include "src/core/player/player.h"
typedef struct {
    audio_port_t fm;
    web_linux_t web;
    const web_catalog_t *catalog;
    web_directory_station_t directory_station;
    fm_scan_t *scan;
    bool selected, stopping, deferred, reported;
    unsigned item;
    uint32_t request;
    int phase;
} web_audio_t;
audio_port_t web_audio_port(web_audio_t *audio,audio_port_t fm,const web_catalog_t *catalog,fm_scan_t *scan);
void web_audio_directory_station(void *,const web_directory_station_t *);
void web_audio_controls(web_audio_t *audio,unsigned volume,bool muted);
#endif
