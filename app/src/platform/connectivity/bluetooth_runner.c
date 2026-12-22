#include "src/platform/connectivity/bluetooth_runner.h"
#include "src/platform/audio/bt_output.h"
#include <stdio.h>

bool bluetooth_runner_start(bluetooth_runner_t *r)
{
    r->started=bluetooth_init(&r->service,linux_bluetooth_io(&r->backend));
    return r->started;
}

void bluetooth_runner_bind(bluetooth_runner_t *r,app_runtime_t *runtime)
{
    if(r->started) app_runtime_bind_bluetooth(runtime,bluetooth_port(&r->service));
}

bool bluetooth_runner_step(bluetooth_runner_t *r)
{
    bool changed=r->started && bluetooth_poll(&r->service);
    char address[18]="",preferred[18];
    bool locked=bt_output_preferred(preferred);
    if(r->started)
        (void)app_runtime_bluetooth_target(&r->service.state,locked,preferred,address);
    bt_output_publish(address);
    return changed;
}

const bt_state_t *bluetooth_runner_state(const bluetooth_runner_t *r)
{ return r->started?&r->service.state:NULL; }

bool bluetooth_runner_close(bluetooth_runner_t *r)
{
    bt_output_publish(NULL);
    bool confirmed=!r->started || bluetooth_close(&r->service);
    printf("UI_BLUETOOTH_CLEANUP confirmed=%u services=external bonds=preserved\n",confirmed);
    return confirmed;
}
