#ifndef RADIO_NETWORK_RUNNER_H
#define RADIO_NETWORK_RUNNER_H
#include "src/platform/connectivity/cellular_linux.h"
#include "src/application/playback/coordinator.h"
#include <pthread.h>
#include <stdint.h>

enum { NETWORK_COMMAND_CAPACITY=64 };
typedef enum { NETWORK_WIFI, NETWORK_CELL, NETWORK_AUTOCONNECT } network_command_kind_t;
typedef struct {
    network_command_kind_t kind;
    wifi_action_t wifi_action;
    cellular_action_t cell_action;
    wifi_network_t network;
    bool has_network,has_value;
    char value[WIFI_SECRET_SIZE];
    uint64_t id,generation;
} network_command_t;
typedef struct {
    wifi_state_t wifi;
    cellular_state_t cellular;
    bool cellular_running,cellular_owned,cellular_fault,wifi_running,wifi_fault;
    bool pending,last_accepted;
    network_command_kind_t last_kind;
    uint64_t revision,id,generation;
    unsigned command_high_water;
    app_snapshot_t operation;
} network_snapshot_t;
typedef struct {
    pthread_mutex_t mutex;
    pthread_cond_t wake;
    pthread_t thread;
    linux_wifi_t *wifi;
    cellular_linux_t *cellular;
    wifi_port_t wifi_port;
    cellular_port_t cell_port;
    network_command_t commands[NETWORK_COMMAND_CAPACITY];
    unsigned head,count,high_water;
    uint64_t next_id,generation;
    network_snapshot_t snapshot;
    app_coordinator_t coordinator;
    bool started,closing,cancel_pending,dispatching,cancel_waiting;
    cellular_action_t cancel_action;
    uint64_t cancel_id,cancel_generation;
} network_runner_t;

bool network_runner_start(network_runner_t *runner,cellular_linux_t *cellular,linux_wifi_t *wifi);
bool network_runner_wifi(network_runner_t *runner,wifi_action_t action,
                         const wifi_network_t *network,const char *value);
bool network_runner_cell(network_runner_t *runner,cellular_action_t action,const char *value);
bool network_runner_autoconnect(network_runner_t *runner);
network_snapshot_t network_runner_snapshot(network_runner_t *runner);
bool network_runner_close(network_runner_t *runner);
#endif
