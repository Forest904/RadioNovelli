#include "platform/capture_runner.h"
#include "ui/microphone_view.h"
#include <stdio.h>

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
    if(camera->status.completed>view->camera_last_completed) {
        view->camera_last_completed=camera->status.completed;
        view->camera_flash_until=now_ms+130;
        view->camera_photo_until=now_ms+950;
        view->dirty=true;
    }
    if(view->page!=PAGE_CAMERA && view->camera_request==CAM_PREVIEW_START)
        view->camera_request=0;
    if(view->page!=PAGE_CAMERA) {
        if(camera->status.state==CAM_CAPTURE)
            (void)camera_client_command(camera,CAM_CANCEL,0);
        else if(camera->status.state==CAM_PREVIEW)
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
