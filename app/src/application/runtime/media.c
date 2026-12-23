#include "src/application/runtime/internal.h"

void app_runtime_bind_cd(app_runtime_t *runtime,app_cd_port_t port,bool automatic_probe)
{
    runtime->media.cd=port;
    runtime->media.cd_auto_probe=automatic_probe;
}
void app_runtime_bind_sd(app_runtime_t *runtime,app_sd_port_t port)
{ runtime->media.sd=port; }
bool app_runtime_media_available(const app_runtime_t *runtime,radio_source_t source)
{ return source==RADIO_CD?runtime->media.cd.command!=NULL:runtime->media.sd.command!=NULL; }
bool app_runtime_media_command(app_runtime_t *runtime,radio_source_t source,cd_command_t command,uint32_t now)
{
    if(source==RADIO_CD) {
        app_cd_port_t port=runtime->media.cd;
        if(command==CD_CMD_EJECT && runtime->player->source==RADIO_CD)
            return app_runtime_media_after_stop(runtime,port.context,port.command,command,now);
        return app_runtime_media(runtime,port.context,port.command,command);
    }
    app_sd_port_t port=runtime->media.sd;
    return app_runtime_media(runtime,port.context,port.command,command);
}
void app_runtime_cd_visible(app_runtime_t *runtime,bool visible)
{
    runtime->media.cd_visible=visible;
}
bool app_runtime_sd_scan(app_runtime_t *runtime,bool cancel)
{
    app_sd_port_t port=runtime->media.sd;
    return app_runtime_signal(runtime,port.context,cancel?port.cancel:port.scan,cancel);
}
cd_snapshot_t app_runtime_cd_snapshot(const app_runtime_t *runtime)
{ return runtime->media.cd_state; }
sd_snapshot_t app_runtime_sd_snapshot(const app_runtime_t *runtime)
{ return runtime->media.sd_state; }
sd_play_snapshot_t app_runtime_sd_play_snapshot(const app_runtime_t *runtime)
{ return runtime->media.sd_play; }
void app_runtime_sd_request_page(app_runtime_t *runtime,unsigned first)
{
    if(!runtime->media.sd_page.valid || runtime->media.sd_page.first!=first) {
        runtime->media.sd_page_requested=true;
        runtime->media.sd_first=first;
    }
}
bool app_runtime_sd_page(const app_runtime_t *runtime,unsigned first,app_sd_page_t *page)
{
    if(!runtime->media.sd_page.valid || runtime->media.sd_page.first!=first ||
       runtime->media.sd_page.catalog.revision!=runtime->media.sd_state.revision) return false;
    *page=runtime->media.sd_page;
    return true;
}
void runtime_media_step(app_runtime_t *runtime,uint32_t now)
{
    app_cd_port_t cd=runtime->media.cd;
    app_sd_port_t sd=runtime->media.sd;
    bool watching=runtime->media.cd_visible && runtime->controls->power==CONTROL_AWAKE;
    if(!watching || !runtime->media.cd_watching) runtime->media.cd_insertion_armed=false;
    if(cd.snapshot || cd.snapshot_try) {
        cd_snapshot_t next=runtime->media.cd_state;
        if(cd.snapshot_try) (void)cd.snapshot_try(cd.context,&next);
        else next=cd.snapshot(cd.context);
        if(next.revision!=runtime->media.cd_state.revision) {
            runtime->media.cd_state=next;
            if(watching && next.state==CD_ABSENT) runtime->media.cd_insertion_armed=true;
            if(watching && ((next.state==CD_READY && next.count) || next.state==CD_DVD_READY) &&
               runtime->media.cd_insertion_armed) {
                runtime->media.cd_insertion_armed=false;
                (void)app_runtime_play(runtime,RADIO_CD,next.state==CD_DVD_READY?
                    cd_dvd_request(next.disc_generation,next.dvd_title):0,now,(app_play_guard_t){0});
            }
        }
        bool absent=next.state==CD_ABSENT || next.state==CD_WAITING;
        if(runtime->media.cd_auto_probe && app_cd_refresh_due(watching,
           absent || next.state==CD_DVD_READY || next.state==CD_READY ||
           next.state==CD_ERROR || next.state==CD_DVD_RUNTIME_ERROR ||
           next.state==CD_DVD_READ_ERROR,now,runtime->media.cd_probe_at)) {
            if(app_runtime_media_command(runtime,RADIO_CD,absent?CD_CMD_REFRESH:CD_CMD_CHECK_DISC,now))
                runtime->media.cd_probe_at=now;
        }
    }
    runtime->media.cd_watching=watching;
    if(sd.catalog_snapshot && runtime->media.sd_play.video && sd.snapshot_try)
        (void)sd.snapshot_try(sd.context,&runtime->media.sd_play);
    if(sd.catalog_snapshot && now-runtime->media.sd_observed_at>=250) {
        (void)sd.catalog_snapshot(sd.catalog_context,&runtime->media.sd_state);
        if(sd.snapshot_try) (void)sd.snapshot_try(sd.context,&runtime->media.sd_play);
        else if(sd.snapshot) runtime->media.sd_play=sd.snapshot(sd.context);
        runtime->media.sd_observed_at=now;
        if(runtime->media.sd_page.valid &&
           runtime->media.sd_page.catalog.revision!=runtime->media.sd_state.revision)
            runtime->media.sd_page_requested=true;
    }
    if(sd.catalog_page && runtime->media.sd_page_requested) {
        app_sd_page_t next={.first=runtime->media.sd_first};
        if(sd.catalog_page(sd.catalog_context,next.first,&next.catalog,next.items,APP_SD_PAGE_SIZE)) {
            next.valid=true; runtime->media.sd_page=next;
            runtime->media.sd_state=next.catalog;
            runtime->media.sd_page_requested=false;
        }
    }
}

bool app_runtime_media(app_runtime_t *runtime,void *context,
                       bool (*command)(void *,cd_command_t),cd_command_t action)
{
    if(!command) return false;
    return runtime_post(runtime,(app_transport_t){.kind=APP_TRANSPORT_MEDIA,.context=context,
        .dispatch.media=command,.action=(unsigned)action});
}

bool app_runtime_media_after_stop(app_runtime_t *runtime,void *context,
                                  bool (*command)(void *,cd_command_t),cd_command_t action,
                                  uint32_t now_ms)
{
    if(!runtime || !command || runtime->controls->power!=CONTROL_AWAKE) return false;
    app_runtime_stop(runtime,now_ms);
    runtime->after_stop=(app_transport_t){.kind=APP_TRANSPORT_MEDIA,.context=context,
        .dispatch.media=command,.action=(unsigned)action};
    runtime->after_stop_pending=true;
    return true;
}

bool app_runtime_signal(app_runtime_t *runtime,void *context,
                        void (*command)(void *),bool cancel)
{
    if(!command) return false;
    app_transport_t intent={.kind=cancel?APP_TRANSPORT_CANCEL:APP_TRANSPORT_SCAN,
        .context=context,.dispatch.signal=command};
    return cancel?runtime_post_cancel(runtime,intent):runtime_post(runtime,intent);
}
