#include "src/application/runtime/internal.h"

void app_runtime_bind_bluetooth(app_runtime_t *runtime,bt_port_t port)
{ if(runtime) runtime->bluetooth=port; }

bool app_runtime_bluetooth_available(const app_runtime_t *runtime)
{ return runtime && runtime->bluetooth.request; }

bool app_runtime_bluetooth(app_runtime_t *runtime,bt_action_t action,const char *path)
{
    bt_port_t port=runtime?runtime->bluetooth:(bt_port_t){0};
    if(!port.request || (path && strlen(path)>=sizeof(((app_transport_t *)0)->path))) return false;
    app_transport_t intent={.kind=APP_TRANSPORT_BLUETOOTH,.context=port.context,
        .dispatch.bluetooth=port.request,.action=(unsigned)action};
    if(path) strcpy(intent.path,path);
    return runtime_post(runtime,intent);
}

bool app_runtime_bluetooth_target(const bt_state_t *state,bool preferred_locked,
                                  const char preferred[18],char address[18])
{
    if(!address) return false;
    address[0]=0;
    if(!state) return false;
    for(unsigned i=0;i<state->count && i<BT_MAX_DEVICES;++i) {
        const bt_device_t *device=&state->devices[i];
        if(device->connected && device->resolved && device->sink && device->pcm &&
           (!preferred_locked || (preferred && !strcmp(preferred,device->address)))) {
            memcpy(address,device->address,18);
            address[17]=0;
            return true;
        }
    }
    return false;
}

bool app_runtime_wifi(app_runtime_t *runtime,wifi_port_t port,wifi_action_t action,
                      const wifi_network_t *network,const char *value)
{
    if(!port.request || (value && strlen(value)>=WIFI_SECRET_SIZE)) return false;
    app_transport_t intent={.kind=APP_TRANSPORT_WIFI,.context=port.context,
        .dispatch.wifi=port.request,.action=(unsigned)action,
        .has_network=network!=NULL,.has_text=value!=NULL};
    if(network) intent.network=*network;
    if(value) strcpy(intent.text,value);
    bool accepted=runtime_post(runtime,intent);
    memset(&intent,0,sizeof(intent));
    return accepted;
}

bool app_runtime_cellular(app_runtime_t *runtime,cellular_port_t port,
                          cellular_action_t action,const char *value)
{
    if(!port.request || (value && strlen(value)>=WIFI_SECRET_SIZE)) return false;
    app_transport_t intent={.kind=APP_TRANSPORT_CELLULAR,.context=port.context,
        .dispatch.cellular=port.request,.action=(unsigned)action,.has_text=value!=NULL};
    if(value) strcpy(intent.text,value);
    bool accepted=(action==CELL_CANCEL || action==CELL_DISABLE)?
        runtime_post_cancel(runtime,intent):runtime_post(runtime,intent);
    memset(&intent,0,sizeof(intent));
    return accepted;
}

bool app_runtime_cellular_after_stop(app_runtime_t *runtime,cellular_port_t port,
                                     cellular_action_t action,uint32_t now_ms)
{
    if(!runtime || !port.request || runtime->controls->power!=CONTROL_AWAKE ||
       action==CELL_CANCEL) return false;
    app_runtime_stop(runtime,now_ms);
    runtime->after_stop=(app_transport_t){.kind=APP_TRANSPORT_CELLULAR,
        .context=port.context,.dispatch.cellular=port.request,.action=(unsigned)action};
    runtime->after_stop_pending=true;
    return true;
}

bool app_runtime_cellular_pending(const app_runtime_t *runtime)
{ return runtime && runtime->after_stop_pending &&
    runtime->after_stop.kind==APP_TRANSPORT_CELLULAR; }
