#ifndef RADIO_LINUX_BLUETOOTH_H
#define RADIO_LINUX_BLUETOOTH_H
#include "src/core/connectivity/bluetooth.h"
#include <dbus/dbus.h>
typedef struct {
    DBusConnection *bus;
    const char *address;
    char owner[128], selected[128];
    bool registered,pairing,pairing_pending;
    atomic_bool *cancel;
} linux_bluetooth_t;
bt_io_t linux_bluetooth_io(linux_bluetooth_t *);
#endif
