#ifndef RADIO_WEB_DIRECTORY_CLIENT_H
#define RADIO_WEB_DIRECTORY_CLIENT_H

#include "src/services/connected/connected_client.h"
#include "src/services/connected/web_directory.h"

/* Worker only. The caller initializes the page with a query and empty results. */
bool web_directory_fetch(const connected_config_t *,const atomic_bool *,web_directory_page_t *);

#endif
