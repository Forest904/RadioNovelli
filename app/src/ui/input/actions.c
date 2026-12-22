#include "src/ui/screens/internal.h"

static void open_youtube(radio_view_t *v,const char *query)
{
    if(!app_runtime_youtube_available(v->application) ||
       app_runtime_resource_active(v->application,SERVICE_CAMERA) ||
       app_runtime_resource_active(v->application,SERVICE_MICROPHONE)) return;
    v->browser_return=v->page;
    v->browser.youtube_mode=true;
    v->browser.youtube_autosubmit=query!=NULL;
    snprintf(v->browser.youtube_query,sizeof(v->browser.youtube_query),"%s",query?query:"");
    v->page=PAGE_BROWSER;
}
bool screen_view_play(radio_view_t *v,radio_source_t source,unsigned item,uint32_t now)
{
    bool accepted=app_runtime_play(v->application,source,item,now,(app_play_guard_t){
        .dab_legacy_unverified=v->dab_legacy_unverified,
        .dab_revision=v->dab_revision,
        .web_network_busy=v->cellular_available &&
            (v->cellular.busy || app_runtime_cellular_pending(v->application))});
    if(accepted && source==RADIO_SD) { v->sd_selection=item; v->sd_selection_valid=true; }
    return accepted;
}

static void password_result(void *context, const char *value)
{
    radio_view_t *v=context;
    if(v->wifi_available) {
        bool ok=app_runtime_wifi_intent(v->application,WIFI_CONNECT,&v->wifi_selected,value);
        snprintf(v->wifi_notice,sizeof(v->wifi_notice),"%s",ok?"":"Credenziali non valide o Wi-Fi occupato. Riprova.");
        if(ok) v->wifi_edit=false;
        v->dirty=true;
        return;
    }
    (void)value; /* U08 validates input only; no connection or credential storage. */
    v->password_tested=true;
    v->dirty=true;
}
static void wifi_field_result(void *context,const char *value)
{
    radio_view_t *v=context; wifi_network_t *n=&v->wifi_selected;
    char *dst=NULL; size_t cap=0;
    switch(v->wifi_field) {
        case WIFI_EDIT_SSID: {
            size_t len=strlen(value); char encoded[129]={0};
            if(len>32) { snprintf(v->wifi_notice,sizeof(v->wifi_notice),"SSID: massimo 32 byte."); break; }
            for(size_t i=0;i<len;++i) snprintf(encoded+4*i,5,"\\x%02x",(unsigned char)value[i]);
            if(!wifi_decode_ssid(encoded,n)) snprintf(v->wifi_notice,sizeof(v->wifi_notice),"Nome rete non valido.");
            break;
        }
        case WIFI_IDENTITY: dst=n->identity; cap=sizeof(n->identity); break;
        case WIFI_ANONYMOUS: dst=n->anonymous; cap=sizeof(n->anonymous); break;
        case WIFI_DOMAIN: dst=n->domain; cap=sizeof(n->domain); break;
        case WIFI_CERTIFICATE: dst=n->certificate; cap=sizeof(n->certificate); break;
    }
    if(dst) {
        if(strlen(value)>=cap) snprintf(v->wifi_notice,sizeof(v->wifi_notice),"Valore troppo lungo.");
        else snprintf(dst,cap,"%s",!strcmp(value,"-")?"":value);
    }
    v->dirty=true;
}
static void time_result(void *context,const char *value)
{
    radio_view_t *v=context;
    if(!app_runtime_time(v->application,APP_TIME_SET,0,value))
        snprintf(v->time_status.error,sizeof(v->time_status.error),"Operazione occupata: riprova.");
    v->dirty=true;
}
static void cellular_apn_result(void *context,const char *value)
{
    radio_view_t *v=context;
    v->cellular_notice[0]=0;
    (void)app_runtime_cellular_intent(v->application,CELL_SET_APN,value);
    v->dirty=true;
}
static void cellular_pin_result(void *context,const char *value)
{
    radio_view_t *v=context;
    v->cellular_notice[0]=0;
    (void)app_runtime_cellular_intent(v->application,CELL_SUBMIT_PIN,value);
    v->dirty=true;
}
void screen_on_action(lv_event_t *event)
{
    lv_obj_t *target = lv_event_get_target_obj(event);
    radio_view_t *v = lv_obj_get_user_data(lv_obj_get_screen(target));
    intptr_t action = (intptr_t)lv_event_get_user_data(event);
    if(action>=BT_ROW_BASE && action<BT_ROW_BASE+BT_MAX_DEVICES && v->bluetooth_available) {
        unsigned i=(unsigned)(action-BT_ROW_BASE);
        if(bt_find(&v->bluetooth,v->bluetooth_rows[i])>=0 && !v->bluetooth.busy) {
            snprintf(v->bluetooth_selected,sizeof(v->bluetooth_selected),"%s",v->bluetooth_rows[i]);
            v->bluetooth_forget_confirm=false;
        }
    } else if(action>=SD_ROW_BASE && action<SD_ROW_BASE+SD_MAX_FILES && app_runtime_media_available(v->application,RADIO_SD)) {
        unsigned item=(unsigned)(action-SD_ROW_BASE);
        if(item<v->sd_status.count && (v->sd_status.state==SD_READY || v->sd_status.state==SD_CANCELLED))
            screen_view_play(v,RADIO_SD,sd_item_request(v->sd_status.generation,item),lv_tick_get());
    } else if(action>=CD_ROW_BASE && action<CD_ROW_BASE+CD_MAX_TRACKS && app_runtime_media_available(v->application,RADIO_CD)) {
        unsigned item=(unsigned)(action-CD_ROW_BASE);
        if(item<v->cd_status.count) screen_view_play(v,RADIO_CD,item,lv_tick_get());
    } else if(action>=WIFI_NET_BASE && action<WIFI_NET_BASE+WIFI_MAX_NETWORKS && v->wifi_available) {
        unsigned index=(unsigned)(action-WIFI_NET_BASE);
        if(index<v->wifi.count && !v->wifi.busy && !v->wifi.connected && !v->wifi.fault &&
           v->wifi.networks[index].supported) {
            v->wifi_selected=v->wifi.networks[index];
            v->wifi_notice[0]=0; v->wifi_manual=false;
            char title[96]; snprintf(title,sizeof(title),"Password Wi-Fi: %s",v->wifi_selected.ssid);
            if(wifi_credentials_valid(&v->wifi_selected,NULL))
                (void)app_runtime_wifi_intent(v->application,WIFI_CONNECT,&v->wifi_selected,NULL);
            else {
                if(wifi_is_enterprise(&v->wifi_selected) || v->wifi_selected.security==WIFI_WEP) v->wifi_edit=true;
                else if(v->wifi_selected.security!=WIFI_OPEN && v->wifi_selected.security!=WIFI_OWE)
                    ui_form_open(&v->form,FORM_PASSWORD,title,password_result,v);
            }
        }
    } else if(action == OPEN_YOUTUBE) {
        open_youtube(v,NULL);
    } else if(action == DETAIL_BASE+9) {
        if(app_runtime_resource_active(v->application,SERVICE_CAMERA) ||
           app_runtime_resource_active(v->application,SERVICE_MICROPHONE)) return;
        app_runtime_stop(v->application,lv_tick_get());
        v->browser_return=PAGE_SETTINGS;
        v->page=PAGE_BROWSER;
    } else if(action == DETAIL_BASE+7) {
        v->page=PAGE_MICROPHONE;
    } else if(action == DETAIL_BASE+6) {
        if(app_runtime_resource_active(v->application,SERVICE_MICROPHONE)) return;
        v->page=PAGE_CAMERA;
    } else if(action >= DETAIL_BASE && action < DETAIL_BASE+6) {
        v->detail = (unsigned)(action-DETAIL_BASE);
        if(v->detail==1 || v->detail==5)
            (void)app_runtime_time(v->application,APP_TIME_READ,0,NULL);
        v->page = PAGE_DETAIL;
    } else if(action >= PLAY_BASE && action < PLAY_BASE+3) {
        radio_source_t source = screen_explored(v);
        unsigned item = (unsigned)(action-PLAY_BASE);
        v->focus[source] = item;
        screen_view_play(v, source, item, lv_tick_get());
    } else if(action >= TAB_BASE && action < TAB_BASE+RADIO_SOURCE_COUNT) {
        radio_source_t source = (radio_source_t)(action-TAB_BASE);
        if(source <= RADIO_WEB) {
            v->radio_tab=source; v->page=PAGE_RADIO;
            v->fm_manual=false; v->dab_scan_confirm=false;
            v->favorite_notice=NULL;
        }
        else { v->music_tab=source; v->page=PAGE_MUSIC;
            if(source==RADIO_SD && app_runtime_media_available(v->application,RADIO_SD) && v->sd_status.state==SD_IDLE)
                (void)app_runtime_sd_scan(v->application,false);
            if(source==RADIO_CD && app_runtime_media_available(v->application,RADIO_CD) && v->cd_status.state==CD_IDLE)
                (void)app_runtime_media_command(v->application,RADIO_CD,CD_CMD_REFRESH,lv_tick_get());
        }
    } else switch(action) {
        case OPEN_UPDATES: v->detail=UPDATES_DETAIL; v->page=PAGE_DETAIL; break;
        case OPEN_EQUALIZER:
            v->detail=EQUALIZER_DETAIL; v->page=PAGE_DETAIL;
            v->legacy_presets=false;
            v->eq_profile=v->output_state==AUDIO_OUTPUT_BT_ACTIVE?EQ_BLUETOOTH:
                v->output_state==AUDIO_OUTPUT_JACK?EQ_WIRED:EQ_INTERNAL;
            v->presets_edit=false; v->preset_notice=NULL; v->preset_scroll=0;
            break;
        case EQ_VIEW_SPEAKER: case EQ_VIEW_WIRED: case EQ_VIEW_BLUETOOTH:
            v->eq_profile=(eq_output_t)(action-EQ_VIEW_SPEAKER);
            break;
        case CELL_PAGE: v->detail=8; v->page=PAGE_DETAIL; break;
        case CELL_APN_EDIT: ui_form_open(&v->form,FORM_APN,"APN dati mobili",cellular_apn_result,v); break;
        case CELL_PIN_EDIT: ui_form_open(&v->form,FORM_PIN,"PIN SIM - un solo tentativo",cellular_pin_result,v); break;
        case CELL_ON: case CELL_DATA: case CELL_OFF_ACTION: case CELL_WIFI_ACTION: case CELL_ABORT:
            if(app_runtime_feature_available(v->application,APP_FEATURE_CELLULAR)) {
                cellular_action_t requested=action==CELL_ON?CELL_ENABLE:action==CELL_DATA?CELL_CONNECT:
                    action==CELL_WIFI_ACTION?CELL_USE_WIFI:action==CELL_ABORT?CELL_CANCEL:CELL_DISABLE;
                if(!cellular_action_available(&v->cellular,requested)) {
                    snprintf(v->cellular_notice,sizeof(v->cellular_notice),"Operazione non disponibile nello stato attuale.");
                    v->dirty=true; break;
                }
                v->cellular_notice[0]=0;
                if(action==CELL_ABORT) {
                    app_runtime_stop(v->application,lv_tick_get());
                    (void)app_runtime_cellular_intent(v->application,CELL_CANCEL,NULL);
                } else {
                    (void)app_runtime_cellular_switch(v->application,
                        requested,lv_tick_get());
                }
            }
            break;
        case BT_SEARCH: case BT_ASSOCIATE: case BT_LINK: case BT_UNLINK: case BT_REMOVE_YES: case BT_ABORT:
            if(app_runtime_bluetooth_available(v->application)) {
                bt_action_t a=action==BT_SEARCH?BT_SCAN:action==BT_ASSOCIATE?BT_PAIR:action==BT_LINK?BT_CONNECT:
                    action==BT_UNLINK?BT_DISCONNECT:action==BT_REMOVE_YES?BT_FORGET:BT_CANCEL;
                (void)app_runtime_bluetooth(v->application,a,v->bluetooth_selected);
                v->bluetooth_forget_confirm=false;
            }
            break;
        case BT_REMOVE: v->bluetooth_forget_confirm=true; break;
        case BT_REMOVE_NO: v->bluetooth_forget_confirm=false; break;
        case SD_SCAN: (void)app_runtime_sd_scan(v->application,false); break;
        case SD_CANCEL: (void)app_runtime_sd_scan(v->application,true); break;
        case SD_PAUSE: case SD_RESUME: case SD_PREVIOUS: case SD_NEXT:
        case SD_SEEK_BACK: case SD_SEEK_FORWARD: case SD_REPEAT: case SD_SHUFFLE:
            (void)app_runtime_media_command(v->application,RADIO_SD,
                                    (cd_command_t)(action-SD_PAUSE),lv_tick_get());
            break;
        case CD_PAUSE: case CD_RESUME: case CD_PREVIOUS: case CD_NEXT:
        case CD_SEEK_BACK: case CD_SEEK_FORWARD: case CD_REPEAT: case CD_SHUFFLE:
        case CD_EJECT:
            if(app_runtime_media_available(v->application,RADIO_CD)) {
                cd_command_t cmd=action==CD_PAUSE?CD_CMD_PAUSE:action==CD_RESUME?CD_CMD_RESUME:
                    action==CD_PREVIOUS?CD_CMD_PREVIOUS:action==CD_NEXT?CD_CMD_NEXT:
                    action==CD_SEEK_BACK?CD_CMD_SEEK_BACK:action==CD_SEEK_FORWARD?CD_CMD_SEEK_FORWARD:
                    action==CD_REPEAT?CD_CMD_REPEAT:action==CD_SHUFFLE?CD_CMD_SHUFFLE:
                    CD_CMD_EJECT;
                (void)app_runtime_media_command(v->application,RADIO_CD,cmd,lv_tick_get());
            }
            break;
        case GO_HOME: v->page=PAGE_HOME; v->resume_available=false; break;
        case GO_RESUME:
            if(v->resume_available && v->resume_page>PAGE_HOME && v->resume_page<=PAGE_DETAIL)
                { v->page=v->resume_page; v->resume_available=false; }
            break;
        case GO_RADIO: v->page=PAGE_RADIO; break;
        case GO_MUSIC: v->page=PAGE_MUSIC;
            if(v->music_tab==RADIO_SD && app_runtime_media_available(v->application,RADIO_SD) && v->sd_status.state==SD_IDLE)
                (void)app_runtime_sd_scan(v->application,false);
            if(app_runtime_media_available(v->application,RADIO_CD) && v->cd_status.state==CD_IDLE)
                (void)app_runtime_media_command(v->application,RADIO_CD,CD_CMD_REFRESH,lv_tick_get());
            break;
        case GO_SETTINGS: case GO_BACK: v->page=PAGE_SETTINGS; break;
        case EQ_AUTO: case EQ_SPEAKER: case EQ_BT: case EQ_WIRED_PROFILE:
            if(action==EQ_AUTO || action==EQ_SPEAKER) v->eq.route=action==EQ_AUTO?3:0;
            v->manual_jack=action==EQ_WIRED_PROFILE && !v->jack_detect;
            app_runtime_jack(v->application,v->manual_jack);
            app_runtime_equalizer(v->application,v->eq);
            break;
        case EQ_RESET:
            app_runtime_factory(v->application,EQ_NATURAL);
            break;
        case EQ_COMPARE:
            app_runtime_compare(v->application,!app_runtime_comparing(v->application));
            break;
        case DISPLAY_TIMEOUT_NEXT:
            v->timeout_seconds=v->timeout_seconds==30?60:v->timeout_seconds==60?120:
                v->timeout_seconds==120?300:30;
            app_runtime_display(v->application,v->brightness,v->timeout_seconds);
            break;
        case TIME_ZONE_NEXT:
            if(app_runtime_time(v->application,APP_TIME_ZONE,v->timezone?0:1,NULL))
                v->timezone=v->timezone?0:1;
            else snprintf(v->time_status.error,sizeof(v->time_status.error),"Operazione occupata: riprova.");
            break;
        case TIME_EDIT:
            ui_form_open(&v->form,FORM_DATETIME,v->timezone?"Ora UTC: AAAA-MM-GG HH:MM":"Ora italiana: AAAA-MM-GG HH:MM",time_result,v);
            break;
        case TIME_REFRESH:
            (void)app_runtime_time(v->application,APP_TIME_READ,0,NULL);
            break;
        case TIME_ATTEST:
            if(!app_runtime_time(v->application,APP_TIME_ATTEST,0,NULL))
                snprintf(v->time_status.error,sizeof(v->time_status.error),"Operazione occupata: riprova.");
            break;
        case TIME_NETWORK:
            if(!app_runtime_time(v->application,APP_TIME_NETWORK,0,NULL))
                snprintf(v->time_status.error,sizeof(v->time_status.error),"Operazione occupata: riprova.");
            break;
        case WIFI_ADD:
            if(v->wifi_available && !v->wifi.busy && !v->wifi.connected && !v->wifi.fault) {
                v->wifi_selected=(wifi_network_t){.supported=true,.hidden=true};
                v->wifi_edit=true; v->wifi_manual=true; v->wifi_notice[0]=0;
            }
            break;
        case WIFI_SECURITY:
            v->wifi_selected.tkip=false;
            if(v->wifi_manual) v->wifi_selected.security=(v->wifi_selected.security+1)%WIFI_UNSUPPORTED;
            else if(wifi_is_enterprise(&v->wifi_selected))
                v->wifi_selected.security=v->wifi_selected.security==WIFI_EAP?WIFI_EAP3:WIFI_EAP;
            break;
        case WIFI_EAP_METHOD: v->wifi_selected.eap=(v->wifi_selected.eap+1)%4; break;
        case WIFI_WEP_AUTH: v->wifi_selected.wep_shared=!v->wifi_selected.wep_shared; break;
        case WIFI_WEP_INDEX: v->wifi_selected.wep_index=(v->wifi_selected.wep_index+1)%4; break;
        case WIFI_CIPHER: v->wifi_selected.tkip=!v->wifi_selected.tkip; break;
        case WIFI_EDIT_SSID: case WIFI_IDENTITY: case WIFI_ANONYMOUS: case WIFI_DOMAIN: case WIFI_CERTIFICATE: {
            v->wifi_field=(unsigned)action; v->wifi_notice[0]=0;
            const char *title=action==WIFI_EDIT_SSID?"Nome rete nascosta (SSID)":action==WIFI_IDENTITY?"Identita Enterprise":
                action==WIFI_ANONYMOUS?"Identita anonima (- per nessuna)":action==WIFI_DOMAIN?"Dominio del server RADIUS":"ID certificati importati da PC";
            ui_form_open(&v->form,FORM_NAME,title,wifi_field_result,v); break;
        }
        case WIFI_EDIT_BACK: v->wifi_edit=false; memset(&v->wifi_selected,0,sizeof(v->wifi_selected)); break;
        case WIFI_SUBMIT:
            if(v->wifi_selected.security==WIFI_OPEN || v->wifi_selected.security==WIFI_OWE ||
               (wifi_is_enterprise(&v->wifi_selected) && v->wifi_selected.eap==WIFI_TLS)) {
                password_result(v,"");
            } else ui_form_open(&v->form,FORM_PASSWORD,v->wifi_selected.security==WIFI_WEP?
                "Chiave WEP: 5/13 ASCII o 10/26 hex":"Password Wi-Fi",password_result,v);
            break;
        case WIFI_PORTAL:
            if(v->wifi_available && v->wifi.connected && !v->wifi.busy &&
               (v->wifi.internet==WIFI_INTERNET_PORTAL || v->wifi.internet==WIFI_INTERNET_UNKNOWN)) {
                v->wifi_portal_generation=v->wifi.link_generation;
                v->browser.portal_mode=true;
                v->page=PAGE_BROWSER;
            }
            break;
        case WIFI_INTERNET_RECHECK:
            if(v->wifi_available && v->wifi.connected)
                (void)app_runtime_wifi_intent(v->application,WIFI_CHECK_INTERNET,NULL,NULL);
            break;
        case WIFI_SEARCH:
            if(v->wifi_available) (void)app_runtime_wifi_intent(v->application,WIFI_SCAN,NULL,NULL);
            break;
        case WIFI_REMOVE: v->wifi_forget_confirm=true; break;
        case WIFI_CANCEL: v->wifi_forget_confirm=false; break;
        case WIFI_CONFIRM:
            v->wifi_forget_confirm=false;
            if(v->wifi_available) (void)app_runtime_wifi_intent(v->application,WIFI_FORGET,NULL,NULL);
            break;
        case EDIT_PASSWORD:
            ui_form_open(&v->form,FORM_PASSWORD,"Password Wi-Fi - prova",password_result,v);
            break;
        case DVD_RETRY:
            (void)app_runtime_media_command(v->application,RADIO_CD,CD_CMD_REFRESH,lv_tick_get());
            break;
        case DVD_PLAY:
            if(v->cd_status.state==CD_DVD_READY) screen_view_play(v,RADIO_CD,cd_dvd_request(v->cd_status.disc_generation,v->cd_status.dvd_title),lv_tick_get());
            break;
        case STOP: app_runtime_stop(v->application,lv_tick_get()); break;
        case RECOGNIZE_MUSIC:
            if(app_runtime_feature_available(v->application,APP_FEATURE_MUSIC) && v->player.status==PLAYER_PLAYING)
                (void)app_runtime_recognize(v->application);
            break;
        case ARTIST_SEARCH:
            if(v->music_query[0] && app_runtime_youtube_available(v->application)) {
                v->artist_origin=v->page;
                strcpy(v->artist_card,v->music_result);
                open_youtube(v,v->music_query);
            }
            break;
        case SUPPORT_TOGGLE:
            if(app_runtime_feature_available(v->application,APP_FEATURE_SUPPORT) && v->update.support_available)
                app_runtime_support(v->application,!v->update.support_enabled);
            break;
        case RELEASE_CHECK: case RELEASE_DOWNLOAD: case RELEASE_INSTALL:
            if(app_runtime_feature_available(v->application,APP_FEATURE_UPDATE)) (void)app_runtime_update(v->application,
                action==RELEASE_CHECK?UPDATE_CHECK:action==RELEASE_DOWNLOAD?UPDATE_DOWNLOAD:UPDATE_INSTALL,
                v->update.available);
            break;
        case FM_DOWN:
            if(v->fm_draft>FM_MIN_KHZ) v->fm_draft-=FM_STEP_KHZ;
            break;
        case FM_UP:
            if(v->fm_draft<FM_MAX_KHZ) v->fm_draft+=FM_STEP_KHZ;
            break;
        case FM_PLAY: case FM_SEEK_DOWN: case FM_SEEK_UP:
            if(v->player.status==PLAYER_STARTING || v->player.status==PLAYER_STOPPING ||
               v->player.status==PLAYER_FAULT) break;
            screen_view_play(v,RADIO_FM,
                fm_request(v->fm_draft,action==FM_SEEK_DOWN?-1:action==FM_SEEK_UP?1:0),lv_tick_get());
            break;
        case FM_MANUAL: v->fm_manual=!v->fm_manual; break;
        case FM_RESCAN:
            app_runtime_scan_rescan(v->application,lv_tick_get());
            break;
        case DAB_REFRESH:
            v->dab_scan_confirm=false;
            app_runtime_dab_refresh(v->application,lv_tick_get(),false);
            break;
        case DAB_SCAN: v->dab_scan_confirm=true; break;
        case DAB_SCAN_BACK: v->dab_scan_confirm=false; break;
        case DAB_SCAN_CONFIRM:
            v->dab_scan_confirm=false;
            app_runtime_dab_refresh(v->application,lv_tick_get(),true);
            break;
        case WAKE:
#ifndef RADIO_UI_LINUX
            app_runtime_wake(v->application);
#endif
            break;
        case GO_PLAYING:
            if(v->player.status == PLAYER_STOPPED) break;
            if(v->player.source <= RADIO_WEB) { v->radio_tab=v->player.source; v->page=PAGE_RADIO; }
            else { v->music_tab=v->player.source; v->page=PAGE_MUSIC; }
            break;
        default: break;
    }
    /* Rebuild only after LVGL finishes dispatching this input event. */
    v->dirty=true;
}
