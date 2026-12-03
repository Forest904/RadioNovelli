#ifndef RADIO_WEB_DIRECTORY_H
#define RADIO_WEB_DIRECTORY_H

#include <stdbool.h>

#define WEB_DIRECTORY_PAGE 25
#define WEB_DIRECTORY_ITEM 10000u
#define WEB_DIRECTORY_FACETS 6
#define WEB_DIRECTORY_VALUES 25
#define WEB_DIRECTORY_LOGO_BYTES 32768

typedef enum {
    WEB_FILTER_NAME, WEB_FILTER_COUNTRY, WEB_FILTER_REGION, WEB_FILTER_CITY,
    WEB_FILTER_GENRE, WEB_FILTER_LANGUAGE, WEB_FILTER_CODEC,
    WEB_FILTER_BITRATE_MIN, WEB_FILTER_BITRATE_MAX, WEB_FILTER_COUNT
} web_directory_filter_t;

typedef struct {
    char filter[WEB_FILTER_COUNT][101];
    char cursor[4096];
    char logo_station[81];
    bool popular;
} web_directory_query_t;

typedef struct {
    char id[81], name[257], url[2049], country[3];
} web_directory_station_t;

typedef enum {
    WEB_DIRECTORY_IDLE, WEB_DIRECTORY_READY, WEB_DIRECTORY_PENDING,
    WEB_DIRECTORY_UNAVAILABLE, WEB_DIRECTORY_REFRESH
} web_directory_status_t;

typedef struct {
    char value[101];
    unsigned count;
} web_directory_facet_t;

typedef struct {
    web_directory_query_t query;
    web_directory_status_t status;
    unsigned count, total;
    unsigned facet_count[WEB_DIRECTORY_FACETS];
    web_directory_facet_t facets[WEB_DIRECTORY_FACETS][WEB_DIRECTORY_VALUES];
    char cursor[4096];
    char logo_station[81];
    unsigned logo_width,logo_height,logo_size;
    unsigned char logo[WEB_DIRECTORY_LOGO_BYTES];
    web_directory_station_t stations[WEB_DIRECTORY_PAGE];
} web_directory_page_t;

#endif
