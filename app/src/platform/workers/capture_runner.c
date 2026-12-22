#include "src/platform/workers/capture_runner.h"
#include <stdio.h>
#include <time.h>

static uint32_t capture_now_ms(void)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC,&now);
    return (uint32_t)((uint64_t)now.tv_sec*1000+now.tv_nsec/1000000);
}

static void archive_release(resource_arbiter_t *resources,resource_service_t service,
                            uint64_t *token,bool safe)
{
    if(!*token) return;
    (void)resources_release_request(resources,service,*token);
    if(safe) (void)resources_release_confirm(resources,service,*token);
    else (void)resources_uncertain(resources,service,*token);
    *token=0;
}

bool capture_runner_camera_intent(void *context,unsigned operation,unsigned id)
{
    camera_archive_runner_t *r=context;
    if(!r->camera) return false;
    if(operation==CAM_LOAD || operation==CAM_DELETE || operation==CAM_ROTATE) {
        if(r->pending || r->token) return false;
        r->operation=operation; r->id=id; r->pending=true;
        if(!++r->generation) ++r->generation;
        return true;
    }
    if(operation==CAM_SCENE || operation==CAM_PATTERN)
        return app_runtime_capture_wait(r->application,SERVICE_CAMERA,
            (app_capture_transition_t){.operation=operation},capture_now_ms());
    if(operation==CAM_CANCEL || operation==CAM_FINISH)
        app_runtime_capture_cancel(r->application,SERVICE_CAMERA);
    return camera_client_command(r->camera,operation,id);
}

void capture_runner_camera_archive_poll(void *context)
{
    camera_archive_runner_t *r=context;
    if(r->token) {
        pthread_mutex_lock(&r->camera->mutex);
        bool finished=!r->camera->queued && r->camera->acknowledged>=r->serial;
        pthread_mutex_unlock(&r->camera->mutex);
        if(!finished) return;
        (void)camera_client_poll(r->camera);
        if(r->operation!=CAM_LOAD && r->camera->status.state==CAM_SAVE) return;
        bool safe=r->operation==CAM_LOAD ||
            (r->camera->status.safe && !r->camera->status.error &&
             r->camera->status.state!=CAM_BLOCKED && r->camera->status.state!=CAM_ERROR &&
             r->camera->status.state!=CAM_FINISHED);
        archive_release(r->resources,SERVICE_GALLERY,&r->token,safe);
    }
    if(!r->pending) return;
    resource_grant_t grant=resources_request(r->resources,SERVICE_GALLERY,
        r->generation,r->operation==CAM_LOAD?RESOURCE_P4_READ:RESOURCE_P4,true);
    if(grant.result!=RESOURCE_GRANTED) return;
    r->token=grant.token;
    if(camera_client_command(r->camera,r->operation,r->id)) {
        pthread_mutex_lock(&r->camera->mutex);
        r->serial=r->camera->serial;
        pthread_mutex_unlock(&r->camera->mutex);
        r->pending=false;
    } else {
        archive_release(r->resources,SERVICE_GALLERY,&r->token,true);
    }
}

void capture_runner_camera_archive_close(camera_archive_runner_t *r,bool safe)
{
    if(r->pending) resources_cancel_pending(r->resources,SERVICE_GALLERY,r->generation);
    r->pending=false;
    /* Quiescence does not prove a pending archive write's p4 commit.
     * Only archive_poll may confirm that lease. */
    if(r->token && r->operation!=CAM_LOAD) safe=false;
    archive_release(r->resources,SERVICE_GALLERY,&r->token,safe);
}

bool capture_runner_microphone_refresh(void *context)
{
    microphone_archive_runner_t *r=context;
    if(!r->microphone || r->pending || r->token) return false;
    r->pending=true;
    if(!++r->generation) ++r->generation;
    return true;
}

void capture_runner_microphone_archive_poll(void *context)
{
    microphone_archive_runner_t *r=context;
    if(r->token) {
        mic_snapshot_t snapshot=mic_snapshot(r->microphone);
        if(snapshot.busy || snapshot.revision==r->revision) return;
        archive_release(r->resources,SERVICE_MIC_ARCHIVE,&r->token,snapshot.safe);
    }
    if(!r->pending) return;
    resource_grant_t grant=resources_request(r->resources,SERVICE_MIC_ARCHIVE,
        r->generation,RESOURCE_P4_READ,true);
    if(grant.result!=RESOURCE_GRANTED) return;
    r->token=grant.token;
    r->revision=mic_snapshot(r->microphone).revision;
    if(mic_command(r->microphone,MIC_REFRESH,0,0,0,0)) r->pending=false;
    else archive_release(r->resources,SERVICE_MIC_ARCHIVE,&r->token,true);
}

void capture_runner_microphone_archive_close(microphone_archive_runner_t *r,bool safe)
{
    if(r->pending) resources_cancel_pending(r->resources,SERVICE_MIC_ARCHIVE,r->generation);
    r->pending=false;
    archive_release(r->resources,SERVICE_MIC_ARCHIVE,&r->token,safe);
}

mic_snapshot_t capture_runner_microphone_step(app_runtime_t *runtime,
    mic_service_t *microphone,camera_client_t *camera,bool scan_running,
    bool scan_failed_release,uint32_t now_ms,void *power_context,
    capture_power_action_t power_action,void *archive_context,
    void (*archive_poll)(void *))
{
    if(!microphone) return (mic_snapshot_t){.safe=true};
    if(archive_poll) archive_poll(archive_context);
    mic_snapshot_t next=mic_snapshot(microphone);
    app_capture_transition_t transition=app_runtime_capture_transition(runtime,SERVICE_MICROPHONE);
    if(transition.operation)
        (void)app_runtime_capture_request(runtime,SERVICE_MICROPHONE,transition.generation);
    if(app_runtime_capture_token(runtime,SERVICE_MICROPHONE) && !next.busy && next.safe &&
       !transition.operation)
        app_runtime_capture_release(runtime,SERVICE_MICROPHONE,true);
    app_runtime_capture_observed(runtime,SERVICE_MICROPHONE,true,next.busy,next.safe,false);
    mic_volume(microphone,runtime->controls->volume,runtime->controls->muted);
    if(!app_runtime_capture_status(runtime,SERVICE_MICROPHONE).visible && (transition.operation || next.busy)) {
        app_runtime_microphone_cancel(runtime);
        transition=app_runtime_capture_transition(runtime,SERVICE_MICROPHONE);
    }
    if(transition.operation) {
        app_capture_plan_t plan=app_runtime_capture_plan(runtime,now_ms,
            transition.started_at,scan_running,scan_failed_release,
            camera_client_busy(camera),!camera || camera->status.safe);
        if(plan.expired) {
            app_runtime_capture_complete(runtime,SERVICE_MICROPHONE,transition.generation);
            app_runtime_capture_notice(runtime,SERVICE_MICROPHONE,
                "Audio non rilasciato: registrazione non avviata");
        } else if(plan.ready) {
            bool new_lease=!app_runtime_capture_token(runtime,SERVICE_MICROPHONE);
            if(app_runtime_capture_request(runtime,SERVICE_MICROPHONE,transition.generation)) {
                bool started=mic_command(microphone,
                    transition.operation==1?MIC_RECORD:MIC_PLAY,
                    transition.source,transition.boost,transition.filter,transition.item);
                app_runtime_capture_complete(runtime,SERVICE_MICROPHONE,transition.generation);
                next=mic_snapshot(microphone);
                if(!started && new_lease)
                    app_runtime_capture_release(runtime,SERVICE_MICROPHONE,true);
                if(!started)
                    app_runtime_capture_notice(runtime,SERVICE_MICROPHONE,
                        "Microfono occupato o non disponibile");
            }
        }
    }
    app_runtime_capture_observed(runtime,SERVICE_MICROPHONE,true,next.busy,next.safe,false);
    input_action_t pending;
    if(app_runtime_capture_take_power(runtime,SERVICE_MICROPHONE,&pending))
        power_action(power_context,pending,0,now_ms);
    return next;
}

bool capture_runner_camera_step(app_runtime_t *runtime,
    camera_client_t *camera,bool scan_running,bool scan_failed_release,
    uint32_t now_ms,void *power_context,capture_power_action_t power_action,
    void *archive_context,void (*archive_poll)(void *))
{
    if(!camera) return false;
    uint64_t previous_revision=camera->status.revision;
    unsigned previous_preview=camera->preview_number;
    bool changed=camera_client_poll(camera);
    if(archive_poll) archive_poll(archive_context);
    changed=changed || previous_revision!=camera->status.revision || previous_preview!=camera->preview_number;
    app_capture_transition_t transition=app_runtime_capture_transition(runtime,SERVICE_CAMERA);
    if(transition.operation)
        (void)app_runtime_capture_request(runtime,SERVICE_CAMERA,transition.generation);
    if(app_runtime_capture_token(runtime,SERVICE_CAMERA) && !transition.operation &&
       camera->status.safe && camera->status.state!=CAM_PREVIEW &&
       !camera_client_busy(camera) && !camera_client_command_pending(camera))
        app_runtime_capture_release(runtime,SERVICE_CAMERA,true);
    app_capture_status_t status=app_runtime_capture_status(runtime,SERVICE_CAMERA);
    if(!status.visible) {
        app_runtime_capture_cancel(runtime,SERVICE_CAMERA);
        transition=app_runtime_capture_transition(runtime,SERVICE_CAMERA);
        if(camera->status.state==CAM_CAPTURE && !camera->pixels.advanced_gallery)
            (void)camera_client_command(camera,CAM_CANCEL,0);
        else if(camera->status.state==CAM_PREVIEW ||
            (camera->pixels.advanced_gallery && !camera->status.safe &&
             (camera->status.state==CAM_CAPTURE || camera->status.state==CAM_SAVE)))
            (void)camera_client_command(camera,CAM_PREVIEW_STOP,0);
    }
    if(status.visible && !transition.operation && !status.deferred_power &&
       runtime->controls->power==CONTROL_AWAKE &&
       !app_runtime_capture_blocks(runtime,SERVICE_MICROPHONE) &&
       (camera->status.state==CAM_OFF || camera->status.state==CAM_READY) &&
       !camera_client_busy(camera) && !camera_client_command_pending(camera)) {
        (void)app_runtime_capture_wait(runtime,SERVICE_CAMERA,
            (app_capture_transition_t){.operation=CAM_PREVIEW_START},now_ms);
        transition=app_runtime_capture_transition(runtime,SERVICE_CAMERA);
    }
    if(transition.operation) {
        app_capture_plan_t plan=app_runtime_capture_plan(runtime,now_ms,
            transition.started_at,scan_running,scan_failed_release,false,true);
        if(plan.expired) {
            app_runtime_capture_complete(runtime,SERVICE_CAMERA,transition.generation);
            app_runtime_capture_notice(runtime,SERVICE_CAMERA,"Audio non rilasciato: camera non avviata");
        } else if(plan.ready) {
            bool new_lease=!app_runtime_capture_token(runtime,SERVICE_CAMERA);
            uint64_t token=app_runtime_capture_request(runtime,SERVICE_CAMERA,
                transition.generation);
            if(token && camera_client_command(camera,transition.operation,0)) {
                camera->status.state=transition.operation==CAM_PREVIEW_START?
                    CAM_PREVIEW:CAM_CAPTURE;
                app_runtime_capture_complete(runtime,SERVICE_CAMERA,transition.generation);
                changed=true;
            } else if(token && new_lease)
                app_runtime_capture_release(runtime,SERVICE_CAMERA,true);
        }
    }
    app_runtime_capture_observed(runtime,SERVICE_CAMERA,true,
        camera_client_busy(camera) || camera_client_command_pending(camera),
        camera->status.safe,camera->status.state==CAM_PREVIEW);
    input_action_t pending;
    if(app_runtime_capture_take_power(runtime,SERVICE_CAMERA,&pending))
        power_action(power_context,pending,0,now_ms);
    return changed;
}
