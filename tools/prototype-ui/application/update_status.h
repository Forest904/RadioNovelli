#ifndef RADIO_UPDATE_STATUS_H
#define RADIO_UPDATE_STATUS_H
#include <stdbool.h>

typedef enum {
    UPDATE_CHECK, UPDATE_DOWNLOAD, UPDATE_INSTALL
} update_action_t;

typedef struct {
    char previous[80], available[80], notice[96];
    bool configured, online, checking, checked, check_failed, busy, staged;
} update_status_t;

#endif
