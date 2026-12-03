#include "platform/capture_runner.h"
#include "ui/microphone_view.h"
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
    if(operation==CAM_SCENE || operation==CAM_PATTERN) {
        if(!r->view || r->view->camera_request) return false;
        r->view->camera_request=operation;
        r->view->camera_wait_at=capture_now_ms();
        app_runtime_stop(r->application,r->view->camera_wait_at);
        r->view->dirty=true;
        return true;
    }
    if((operation==CAM_CANCEL || operation==CAM_FINISH) && r->view) {
        r->view->camera_request=0; r->view->dirty=true;
    }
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

void capture_runner_microphone_step(app_runtime_t *runtime,radio_view_t *view,
    mic_service_t *microphone,camera_client_t *camera,bool scan_running,
    bool scan_failed_release,uint32_t now_ms,void *power_context,
    capture_power_action_t power_action,void *archive_context,
    void (*archive_poll)(void *))
{
    if(!microphone) return;
    if(archive_poll) archive_poll(archive_context);
    mic_snapshot_t next=mic_snapshot(microphone);
    if(!view->microphone_request)
        app_runtime_capture_cancel_pending(runtime,SERVICE_MICROPHONE);
    if(view->microphone_request)
        (void)app_runtime_capture_request(runtime,SERVICE_MICROPHONE,view->microphone_wait_at);
    if(app_runtime_capture_token(runtime,SERVICE_MICROPHONE) && !next.busy && next.safe &&
       !view->microphone_request)
        app_runtime_capture_release(runtime,SERVICE_MICROPHONE,true);
    if(next.revision!=view->microphone_status.revision) {
        if(next.count>view->microphone_status.count) view->microphone_selected=next.count-1;
        view->microphone_status=next;
        view->dirty=true;
    }
    mic_volume(microphone,view->controls->volume,view->controls->muted);
    if(view->page!=PAGE_MICROPHONE && (view->microphone_request || next.busy))
        microphone_view_stop(view);
    if(view->microphone_request) {
        app_capture_plan_t plan=app_runtime_capture_plan(runtime,now_ms,
            view->microphone_wait_at,scan_running,scan_failed_release,
            camera_client_busy(camera),!camera || camera->status.safe);
        if(plan.expired) {
            view->microphone_request=0;
            view->dirty=true;
            snprintf(view->microphone_status.message,sizeof(view->microphone_status.message),
                "Audio non rilasciato: registrazione non avviata");
        } else if(plan.ready) {
            bool new_lease=!app_runtime_capture_token(runtime,SERVICE_MICROPHONE);
            if(app_runtime_capture_request(runtime,SERVICE_MICROPHONE,
               view->microphone_wait_at)) {
                unsigned id=view->microphone_selected<next.count?
                    next.records[view->microphone_selected].id:0;
                bool started=mic_command(microphone,
                    view->microphone_request==1?MIC_RECORD:MIC_PLAY,
                    view->microphone_source,view->microphone_boost,
                    view->microphone_filter,id);
                view->microphone_request=0;
                view->microphone_status=mic_snapshot(microphone);
                view->dirty=true;
                if(!started && new_lease)
                    app_runtime_capture_release(runtime,SERVICE_MICROPHONE,true);
                if(!started)
                    snprintf(view->microphone_status.message,
                        sizeof(view->microphone_status.message),
                        "Microfono occupato o non disponibile");
            }
        }
    }
    if(view->microphone_power_request && !view->microphone_status.busy &&
       view->microphone_status.safe) {
        input_action_t pending=(input_action_t)(view->microphone_power_request-1);
        view->microphone_power_request=0;
        power_action(power_context,pending,0,now_ms);
    }
}

bool capture_runner_camera_step(app_runtime_t *runtime,radio_view_t *view,
    camera_client_t *camera,bool scan_running,bool scan_failed_release,
    uint32_t now_ms,void *power_context,capture_power_action_t power_action,
    void *archive_context,void (*archive_poll)(void *))
{
    if(!camera) return true;
    if(camera_client_poll(camera) &&
       !radio_view_camera_state(view,&camera->status,&camera->pixels,
                                camera->preview_number)) return false;
    if(archive_poll) archive_poll(archive_context);
    if(!view->camera_request)
        app_runtime_capture_cancel_pending(runtime,SERVICE_CAMERA);
    if(view->camera_request)
        (void)app_runtime_capture_request(runtime,SERVICE_CAMERA,view->camera_wait_at);
    if(app_runtime_capture_token(runtime,SERVICE_CAMERA) && !view->camera_request &&
       camera->status.safe && camera->status.state!=CAM_PREVIEW &&
       !camera_client_busy(camera))
        app_runtime_capture_release(runtime,SERVICE_CAMERA,true);
    if(view->page==PAGE_CAMERA && camera->pixels.advanced_gallery &&
       camera->status.state==CAM_SAVE && camera->status.request>view->camera_last_flash) {
        view->camera_last_flash=camera->status.request;
        view->camera_flash_until=now_ms+130;
        view->dirty=true;
    }
    if(camera->status.completed>view->camera_last_completed) {
        view->camera_last_completed=camera->status.completed;
        if(!camera->pixels.advanced_gallery) {
            view->camera_flash_until=now_ms+130;
            view->camera_photo_until=now_ms+950;
        }
        view->dirty=true;
    }
    if(view->page!=PAGE_CAMERA && view->camera_request==CAM_PREVIEW_START)
        view->camera_request=0;
    if(view->page!=PAGE_CAMERA) {
        if(camera->status.state==CAM_CAPTURE && !camera->pixels.advanced_gallery)
            (void)camera_client_command(camera,CAM_CANCEL,0);
        else if(camera->status.state==CAM_PREVIEW ||
            (camera->pixels.advanced_gallery && !camera->status.safe &&
             (camera->status.state==CAM_CAPTURE || camera->status.state==CAM_SAVE)))
            (void)camera_client_command(camera,CAM_PREVIEW_STOP,0);
    }
    if(view->page==PAGE_CAMERA && !view->camera_request && !view->camera_power_request &&
       !microphone_view_blocks(view) &&
       (camera->status.state==CAM_OFF || camera->status.state==CAM_READY) &&
       !camera_client_busy(camera)) {
        view->camera_request=CAM_PREVIEW_START;
        view->camera_wait_at=now_ms;
        app_runtime_stop(runtime,now_ms);
        view->dirty=true;
    }
    if(view->camera_request) {
        app_capture_plan_t plan=app_runtime_capture_plan(runtime,now_ms,
            view->camera_wait_at,scan_running,scan_failed_release,false,true);
        if(plan.expired) {
            view->camera_request=0;
            view->dirty=true;
            snprintf(view->camera_status.message,sizeof(view->camera_status.message),
                "Audio non rilasciato: camera non avviata");
        } else if(plan.ready) {
            bool new_lease=!app_runtime_capture_token(runtime,SERVICE_CAMERA);
            uint64_t token=app_runtime_capture_request(runtime,SERVICE_CAMERA,
                view->camera_wait_at);
            if(token && camera_client_command(camera,view->camera_request,0)) {
                camera->status.state=view->camera_request==CAM_PREVIEW_START?
                    CAM_PREVIEW:CAM_CAPTURE;
                view->camera_status.state=camera->status.state;
                view->camera_request=0;
                view->dirty=true;
            } else if(token && new_lease)
                app_runtime_capture_release(runtime,SERVICE_CAMERA,true);
        }
    }
    if(view->camera_power_request && !camera_client_busy(camera) && camera->status.safe &&
       (camera->status.state==CAM_FINISHED || camera->status.state==CAM_BLOCKED ||
        camera->status.state==CAM_READY || camera->status.state==CAM_OFF)) {
        input_action_t pending=(input_action_t)(view->camera_power_request-1);
        view->camera_power_request=0;
        power_action(power_context,pending,0,now_ms);
    }
    return true;
}
