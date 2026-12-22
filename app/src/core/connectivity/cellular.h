#ifndef RADIO_CELLULAR_H
#define RADIO_CELLULAR_H
#include <stdbool.h>
typedef enum { CELL_WIFI, CELL_OFF, CELL_STARTING, CELL_PIN, CELL_SIM_MISSING,
    CELL_SIM_BLOCKED, CELL_SEARCHING, CELL_ROAMING, CELL_REGISTERED, CELL_CONNECTING, CELL_ONLINE,
    CELL_STOPPING, CELL_ERROR, CELL_FAULT, CELL_PIN_LIMIT } cellular_phase_t;
typedef enum { CELL_ENABLE, CELL_CONNECT, CELL_DISABLE, CELL_USE_WIFI, CELL_SET_APN,
    CELL_SUBMIT_PIN, CELL_CANCEL, CELL_REFRESH } cellular_action_t;
typedef struct {
    cellular_phase_t phase;
    bool busy, wifi_selected, apn_set;
    char message[160], operator_name[64];
} cellular_state_t;
typedef struct {
    void *context;
    bool (*request)(void *,cellular_action_t,const char *);
} cellular_port_t;
bool cellular_apn_valid(const char *s);
bool cellular_pin_valid(const char *s);
bool cellular_action_available(const cellular_state_t *,cellular_action_t);
#endif
