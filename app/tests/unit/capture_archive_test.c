#include "src/platform/workers/capture_runner.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static mic_snapshot_t microphone_state;
static unsigned microphone_calls;
mic_snapshot_t __wrap_mic_snapshot(mic_service_t *service)
{ (void)service; return microphone_state; }
bool __wrap_mic_command(mic_service_t *service,mic_command_t command,
                        unsigned source,unsigned boost,unsigned filter,unsigned id)
{
    (void)service; (void)source; (void)boost; (void)filter; (void)id;
    assert(command==MIC_REFRESH);
    ++microphone_calls;
    microphone_state.busy=true;
    return true;
}
static void publish(camera_client_t *client,unsigned state,bool safe,bool error)
{
    pthread_mutex_lock(&client->mutex);
    client->queued=false;
    client->pending=(cam_snapshot_t){.safe=safe,.error=error,.state=state};
    client->changed=true;
    client->acknowledged=client->serial;
    pthread_mutex_unlock(&client->mutex);
}

static void case_archive(bool safe)
{
    resource_arbiter_t resources;
    resources_init(&resources);
    camera_client_t *client=calloc(1,sizeof(*client));
    assert(client && !pthread_mutex_init(&client->mutex,NULL));
    camera_archive_runner_t runner={.resources=&resources,.camera=client};
    assert(capture_runner_camera_intent(&runner,CAM_DELETE,7));
    assert(!capture_runner_camera_intent(&runner,CAM_DELETE,7));
    capture_runner_camera_archive_poll(&runner);
    assert(resources.slots[SERVICE_GALLERY].state==LEASE_HELD);
    assert(client->queued && runner.token);
    assert(!capture_runner_camera_intent(&runner,CAM_LOAD,8));
    capture_runner_camera_archive_poll(&runner);
    assert(resources.slots[SERVICE_GALLERY].state==LEASE_HELD);
    publish(client,CAM_SAVE,true,false); /* RPC ACK precedes p4 commit. */
    capture_runner_camera_archive_poll(&runner);
    assert(resources.slots[SERVICE_GALLERY].state==LEASE_HELD);
    publish(client,safe?CAM_READY:CAM_BLOCKED,true,!safe);
    capture_runner_camera_archive_poll(&runner);
    assert(resources.slots[SERVICE_GALLERY].state==
           (safe?LEASE_FREE:LEASE_UNCERTAIN));
    capture_runner_camera_archive_close(&runner,true);
    assert(resources.slots[SERVICE_GALLERY].state==
           (safe?LEASE_FREE:LEASE_UNCERTAIN));
    pthread_mutex_destroy(&client->mutex);
    free(client);
}

static void case_close_during_delete(void)
{
    resource_arbiter_t resources;
    resources_init(&resources);
    camera_client_t *client=calloc(1,sizeof(*client));
    assert(client && !pthread_mutex_init(&client->mutex,NULL));
    camera_archive_runner_t runner={.resources=&resources,.camera=client};
    assert(capture_runner_camera_intent(&runner,CAM_DELETE,9));
    capture_runner_camera_archive_poll(&runner);
    client->status=(cam_snapshot_t){.safe=true,.error=true,.state=CAM_BLOCKED};
    capture_runner_camera_archive_close(&runner,true);
    assert(resources.slots[SERVICE_GALLERY].state==LEASE_UNCERTAIN);
    pthread_mutex_destroy(&client->mutex);
    free(client);
}

static void case_finish_does_not_confirm_delete(void)
{
    resource_arbiter_t resources;
    resources_init(&resources);
    camera_client_t *client=calloc(1,sizeof(*client));
    assert(client && !pthread_mutex_init(&client->mutex,NULL));
    camera_archive_runner_t runner={.resources=&resources,.camera=client};
    assert(capture_runner_camera_intent(&runner,CAM_DELETE,10));
    capture_runner_camera_archive_poll(&runner);
    /* Shutdown may replace the queued delete with CAM_FINISH. */
    publish(client,CAM_FINISHED,true,false);
    capture_runner_camera_archive_poll(&runner);
    assert(resources.slots[SERVICE_GALLERY].state==LEASE_UNCERTAIN);
    capture_runner_camera_archive_close(&runner,true);
    assert(resources.slots[SERVICE_GALLERY].state==LEASE_UNCERTAIN);
    pthread_mutex_destroy(&client->mutex);
    free(client);
}

int main(void)
{
    case_archive(true);
    case_archive(false);
    case_close_during_delete();
    case_finish_does_not_confirm_delete();
    resource_arbiter_t resources;
    resources_init(&resources);
    microphone_state=(mic_snapshot_t){.revision=1,.safe=true};
    microphone_archive_runner_t microphone={.resources=&resources,
        .microphone=(mic_service_t *)&resources};
    assert(capture_runner_microphone_refresh(&microphone));
    assert(!capture_runner_microphone_refresh(&microphone));
    capture_runner_microphone_archive_poll(&microphone);
    assert(microphone_calls==1 && microphone.token);
    capture_runner_microphone_archive_poll(&microphone);
    assert(resources.slots[SERVICE_MIC_ARCHIVE].state==LEASE_HELD);
    microphone_state.busy=false;
    microphone_state.revision=2;
    microphone_state.safe=false;
    capture_runner_microphone_archive_poll(&microphone);
    assert(resources.slots[SERVICE_MIC_ARCHIVE].state==LEASE_UNCERTAIN);
    capture_runner_microphone_archive_close(&microphone,true);
    assert(resources.slots[SERVICE_MIC_ARCHIVE].state==LEASE_UNCERTAIN);
    puts("PASS: repeated gallery intent, late ACK and uncertain release");
    return 0;
}
