#ifndef RADIO_BLUETOOTH_H
#define RADIO_BLUETOOTH_H
#include <stdbool.h>
#include <stdint.h>
#include <pthread.h>
#include <stdatomic.h>
#define BT_MAX_DEVICES 48
#define BT_SINK_UUID "0000110b-0000-1000-8000-00805f9b34fb"
typedef enum { BT_IDLE, BT_SEARCHING, BT_PAIRING, BT_CONNECTING, BT_DISCONNECTING,
    BT_FORGETTING, BT_ABSENT, BT_ERROR, BT_UNAVAILABLE, BT_CANCELLED } bt_phase_t;
typedef enum { BT_REFRESH, BT_SCAN, BT_PAIR, BT_CONNECT, BT_DISCONNECT, BT_FORGET, BT_CANCEL } bt_action_t;
typedef struct {
    char path[128], address[18], name[96];
    bool paired, connected, resolved, sink, pcm;
} bt_device_t;
typedef struct {
    bt_device_t devices[BT_MAX_DEVICES];
    unsigned count;
    bool available, busy, discovering, truncated, cleanup_failed;
    bt_phase_t phase;
    char message[160];
    uint32_t revision;
} bt_state_t;
typedef struct { void *context; bool (*request)(void *,bt_action_t,const char *); } bt_port_t;
/* All IO runs on the worker. call() must service its scoped pairing agent,
 * bound waits and honour cancel; read() returns a complete authoritative snapshot. */
typedef struct {
    void *context;
    bool (*read)(void *,bt_state_t *,atomic_bool *);
    bool (*call)(void *,const char *,const char *,unsigned,atomic_bool *);
    void (*close)(void *);
} bt_io_t;
typedef struct {
    bt_state_t state, published;
    bt_io_t io;
    pthread_t thread;
    pthread_mutex_t mutex;
    atomic_bool cancel,stop;
    bool started,queued,active;
    bt_action_t action;
    char target[128];
} bluetooth_t;
bool bluetooth_init(bluetooth_t *,bt_io_t);
bt_port_t bluetooth_port(bluetooth_t *);
bool bluetooth_poll(bluetooth_t *);
bool bluetooth_close(bluetooth_t *);
int bt_find(const bt_state_t *,const char *);
void bt_upsert(bt_state_t *,const bt_device_t *);
const char *bt_connection_status(const bt_state_t *);
bool bt_agent_allows(const char *owner,const char *sender,const char *selected,
    const char *device,const char *method,const char *uuid,bool pairing,bool cancelled);
#endif
