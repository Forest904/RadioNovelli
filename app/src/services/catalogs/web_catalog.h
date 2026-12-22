#ifndef RADIO_WEB_CATALOG_H
#define RADIO_WEB_CATALOG_H
#include <stdbool.h>
#include <stddef.h>
#define WEB_MAX_STATIONS 10000
#define WEB_PAGE_SIZE 24
typedef enum { WEB_READY, WEB_EMPTY, WEB_ABSENT, WEB_INVALID } web_status_t;
typedef struct {
    const char *id, *name, *url, *region, *codec;
    bool directory_ok, roma;
} web_station_t;
typedef struct {
    char *storage;
    web_station_t *stations;
    unsigned count, roma_count, skipped;
    unsigned selected; /* Stable index in the complete catalog, not a page index. */
    bool has_selection;
    web_status_t status;
} web_catalog_t;
/* Initialize fresh/closed storage; close before reloading. No I/O during browsing. */
void web_catalog_parse(web_catalog_t *catalog, const unsigned char *data, size_t size);
/* Optional local file override for diagnosis. NULL loads the app's snapshot. */
void web_catalog_open(web_catalog_t *catalog, const char *path);
void web_catalog_close(web_catalog_t *catalog);
unsigned web_catalog_count(const web_catalog_t *catalog, bool roma);
const web_station_t *web_catalog_at(const web_catalog_t *catalog, bool roma, unsigned index);
bool web_catalog_select(web_catalog_t *catalog, bool roma, unsigned index);
#endif
