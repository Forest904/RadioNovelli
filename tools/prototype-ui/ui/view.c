#include "ui/view.h"
#include "ui/country_flag.h"
#include "ui/theme.h"
#include "ui/personal.h"
#include "ui/camera_view.h"
#include "ui/microphone_view.h"
#include "core/fm_request.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { GO_HOME=1, GO_RADIO, GO_MUSIC, GO_SETTINGS, GO_BACK, GO_PLAYING, GO_RESUME,
       STOP, WAKE, EDIT_PASSWORD, FM_DOWN, FM_UP, FM_PLAY, FM_SEEK_DOWN, FM_SEEK_UP,
       FM_RESCAN, DAB_REFRESH=30, DAB_SCAN, DAB_SCAN_CONFIRM, DAB_SCAN_BACK,
       TAB_BASE=20, PLAY_BASE=40, DETAIL_BASE=60,
       WIFI_SEARCH=70, WIFI_REMOVE, WIFI_CONFIRM, WIFI_CANCEL, WIFI_ADD, WIFI_SECURITY,
       WIFI_EAP_METHOD, WIFI_EDIT_SSID, WIFI_IDENTITY, WIFI_ANONYMOUS, WIFI_DOMAIN,
       WIFI_CERTIFICATE, WIFI_SUBMIT, WIFI_EDIT_BACK, WIFI_WEP_AUTH, WIFI_WEP_INDEX, WIFI_CIPHER, WIFI_NET_BASE=100,
       WEB_ITALIA=200, WEB_ROMA, WEB_PREV, WEB_NEXT, WEB_PLAY, WEB_ROW_BASE=300,
       CD_PAUSE=WEB_ROW_BASE+WEB_PAGE_SIZE, CD_RESUME, CD_PREVIOUS,
       CD_NEXT, CD_SEEK_BACK, CD_SEEK_FORWARD, CD_REPEAT, CD_SHUFFLE,
       CD_EJECT, CD_ROW_BASE,
       SD_SCAN=CD_ROW_BASE+CD_MAX_TRACKS, SD_CANCEL, SD_PAUSE, SD_RESUME,
       SD_PREVIOUS, SD_NEXT, SD_SEEK_BACK, SD_SEEK_FORWARD, SD_REPEAT, SD_SHUFFLE,
       SD_ROW_BASE,
       BT_SEARCH=SD_ROW_BASE+SD_MAX_FILES, BT_ASSOCIATE, BT_LINK, BT_UNLINK,
       BT_REMOVE, BT_REMOVE_YES, BT_REMOVE_NO, BT_ABORT, BT_ROW_BASE,
       DISPLAY_TIMEOUT_NEXT=BT_ROW_BASE+BT_MAX_DEVICES, TIME_EDIT, TIME_REFRESH, TIME_ATTEST, TIME_NETWORK, TIME_ZONE_NEXT, CELL_PAGE, CELL_ON, CELL_DATA, CELL_OFF_ACTION, CELL_WIFI_ACTION, CELL_APN_EDIT, CELL_PIN_EDIT, CELL_ABORT, EQ_AUTO, EQ_SPEAKER, EQ_BT, EQ_RESET, EQ_WIRED_PROFILE };
_Static_assert(SD_SCAN>=CD_ROW_BASE+CD_MAX_TRACKS,"SD/CD actions overlap");
enum { RELEASE_CHECK=EQ_WIRED_PROFILE+1, RELEASE_DOWNLOAD, RELEASE_INSTALL, RECOGNIZE_MUSIC, ARTIST_SEARCH, DVD_RETRY, DVD_PLAY, OPEN_UPDATES, WIFI_PORTAL, WIFI_INTERNET_RECHECK, OPEN_YOUTUBE, SUPPORT_TOGGLE };
_Static_assert(CD_PAUSE>=WEB_ROW_BASE+WEB_PAGE_SIZE,"CD/Web actions overlap");
enum { UPDATES_DETAIL=10, EQUALIZER_DETAIL=11 };
enum { OPEN_EQUALIZER=18200, EQ_VIEW_SPEAKER, EQ_VIEW_WIRED, EQ_VIEW_BLUETOOTH };
static const char *const sections[] = {"Display", "Data e ora", "Uscite audio", "Wi-Fi", "Bluetooth", "Diagnostica"};
static const char *const values[] = {"Luminosità e timeout", "Impostazione manuale", "Speaker, cuffie e Bluetooth", "Non connesso", "Nessuna cuffia connessa", "Stato del sistema"};

static const char *diagnostic_player_error(player_error_t error)
{
    static const char *const names[]={"nessuno","avvio fallito","timeout avvio","riproduzione fallita",
        "rilascio fallito","Web irraggiungibile","errore TLS","ora Web incerta",
        "formato Web","rete Web interrotta"};
    return (unsigned)error<sizeof(names)/sizeof(*names)?names[error]:"errore sconosciuto";
}
static void station_image(radio_view_t *v,lv_obj_t *parent,const char *id,const fm_rds_t *rds,
                          int x,int y,unsigned side)
{
    size_t bytes=0; unsigned w=0,h=0;
    const uint8_t *png=app_runtime_station_art(v->application,id,rds,&bytes,&w,&h);
    if(!png || !w || !h) return;
    v->station_image=(lv_image_dsc_t){.header={.magic=LV_IMAGE_HEADER_MAGIC,.cf=LV_COLOR_FORMAT_RAW_ALPHA,
        .w=w,.h=h},.data_size=(uint32_t)bytes,.data=png};
    lv_obj_t *img=lv_image_create(parent); lv_image_set_src(img,&v->station_image);
    lv_image_set_pivot(img,0,0); lv_image_set_scale(img,256*side/(w>h?w:h)); lv_obj_set_pos(img,x,y);
    lv_obj_remove_flag(img,LV_OBJ_FLAG_CLICKABLE);
}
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
enum {
    DIRECTORY_OPEN=18000, DIRECTORY_FILTERS, DIRECTORY_CLEAR, DIRECTORY_FIRST,
    DIRECTORY_NEXT, DIRECTORY_PLAY, DIRECTORY_SORT, DIRECTORY_FIELD_BASE=18020,
    DIRECTORY_ROW_BASE=18040, DIRECTORY_VALUE_BASE=18070, DIRECTORY_EDIT=18100
};
static const char *const directory_labels[WEB_FILTER_COUNT]={
    "Cerca per nome","Paese (codice ISO)","Regione","Città","Genere",
    "Lingua","Codec","Bitrate minimo","Bitrate massimo"
};
static void directory_submit(radio_view_t *v)
{
    v->directory_busy=app_runtime_directory(v->application,&v->directory_query);
    v->dirty=true;
}
static void directory_filter_result(void *context,const char *value)
{
    radio_view_t *v=context;
    unsigned field=v->directory_filter;
    snprintf(v->directory_query.filter[field],sizeof(v->directory_query.filter[field]),
             "%s",!strcmp(value,"-")?"":value);
    if(field==WEB_FILTER_COUNTRY) v->directory_query.filter[WEB_FILTER_REGION][0]=0;
    if(field==WEB_FILTER_COUNTRY || field==WEB_FILTER_REGION)
        v->directory_query.filter[WEB_FILTER_CITY][0]=0;
    v->directory_query.cursor[0]=0;
    v->directory_query.logo_station[0]=0;
    directory_submit(v);
}
static bool view_play(radio_view_t *v,radio_source_t source,unsigned item,uint32_t now)
{
    bool accepted=app_runtime_play(v->application,source,item,now,(app_play_guard_t){
        .dab_legacy_unverified=v->dab_legacy_unverified,
        .dab_revision=v->dab_revision,
        .web_network_busy=v->cellular_available &&
            (v->cellular.busy || app_runtime_cellular_pending(v->application))});
    if(accepted && source==RADIO_SD) { v->sd_selection=item; v->sd_selection_valid=true; }
    return accepted;
}
static radio_source_t explored(const radio_view_t *v)
{
    return v->page == PAGE_MUSIC ? v->music_tab : v->radio_tab;
}
static const char *item_name(const radio_view_t *v, radio_source_t source, unsigned index)
{
    if(source==RADIO_SD) {
        if(v->sd_play_path[0] && v->sd_play_path_item==v->sd_play.item &&
           v->sd_play_path_generation==v->sd_status.generation) {
            const char *name=strrchr(v->sd_play_path,'/');
            return name?name+1:v->sd_play_path;
        }
        return "microSD";
    }
    if(source==RADIO_CD && cd_is_dvd(index)) return "DVD-Video";
    if(source==RADIO_CD && app_runtime_media_available(v->application,RADIO_CD) && index<v->cd_status.count) {
        if(v->cd_status.titles[index][0]) return v->cd_status.titles[index];
        static char cd_name[32];
        snprintf(cd_name,sizeof(cd_name),"Traccia %u",v->cd_status.tracks[index]);
        return cd_name;
    }
    if(source==RADIO_WEB && index==WEB_DIRECTORY_ITEM) return v->directory_playing;
    if(source==RADIO_WEB && v->web && index<v->web->count) return v->web->stations[index].name;
    const radio_item_t *item=radio_catalog_item(v->catalog,source,index);
    return item ? item->title : "Elemento non disponibile";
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
static void on_action(lv_event_t *event)
{
    lv_obj_t *target = lv_event_get_target_obj(event);
    radio_view_t *v = lv_obj_get_user_data(lv_obj_get_screen(target));
    intptr_t action = (intptr_t)lv_event_get_user_data(event);
    if(action>=DIRECTORY_FIELD_BASE && action<DIRECTORY_FIELD_BASE+WEB_FILTER_COUNT) {
        v->directory_filter=(unsigned)(action-DIRECTORY_FIELD_BASE);
        if(v->directory_filter>=WEB_FILTER_COUNTRY && v->directory_filter<=WEB_FILTER_CODEC)
            v->directory_values=true;
        else ui_form_open(&v->form,FORM_NAME,directory_labels[v->directory_filter],directory_filter_result,v);
    } else if(action>=DIRECTORY_VALUE_BASE && action<DIRECTORY_VALUE_BASE+WEB_DIRECTORY_VALUES) {
        unsigned index=(unsigned)(action-DIRECTORY_VALUE_BASE);
        unsigned facet=v->directory_filter-WEB_FILTER_COUNTRY;
        if(v->directory_values && facet<WEB_DIRECTORY_FACETS &&
           index<v->directory_page.facet_count[facet]) {
            directory_filter_result(v,v->directory_page.facets[facet][index].value);
            v->directory_values=false;
        }
    } else if(action>=DIRECTORY_ROW_BASE && action<DIRECTORY_ROW_BASE+WEB_DIRECTORY_PAGE) {
        v->directory_selected=(unsigned)(action-DIRECTORY_ROW_BASE);
        if(v->directory_selected<v->directory_page.count) {
            const char *id=v->directory_page.stations[v->directory_selected].id;
            if(strcmp(v->directory_query.logo_station,id)) {
                strcpy(v->directory_query.logo_station,id);
                directory_submit(v);
            }
        }
    } else if(action>=BT_ROW_BASE && action<BT_ROW_BASE+BT_MAX_DEVICES && v->bluetooth_available) {
        unsigned i=(unsigned)(action-BT_ROW_BASE);
        if(bt_find(&v->bluetooth,v->bluetooth_rows[i])>=0 && !v->bluetooth.busy) {
            snprintf(v->bluetooth_selected,sizeof(v->bluetooth_selected),"%s",v->bluetooth_rows[i]);
            v->bluetooth_forget_confirm=false;
        }
    } else if(action>=WEB_ROW_BASE && action<WEB_ROW_BASE+WEB_PAGE_SIZE && v->web) {
        unsigned index=v->web_page[v->web_roma]*WEB_PAGE_SIZE+(unsigned)(action-WEB_ROW_BASE);
        (void)app_runtime_web_select(v->application,v->web_roma,index);
    } else if(action>=SD_ROW_BASE && action<SD_ROW_BASE+SD_MAX_FILES && app_runtime_media_available(v->application,RADIO_SD)) {
        unsigned item=(unsigned)(action-SD_ROW_BASE);
        if(item<v->sd_status.count && (v->sd_status.state==SD_READY || v->sd_status.state==SD_CANCELLED))
            view_play(v,RADIO_SD,sd_item_request(v->sd_status.generation,item),lv_tick_get());
    } else if(action>=CD_ROW_BASE && action<CD_ROW_BASE+CD_MAX_TRACKS && app_runtime_media_available(v->application,RADIO_CD)) {
        unsigned item=(unsigned)(action-CD_ROW_BASE);
        if(item<v->cd_status.count) view_play(v,RADIO_CD,item,lv_tick_get());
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
        radio_source_t source = explored(v);
        unsigned item = (unsigned)(action-PLAY_BASE);
        v->focus[source] = item;
        view_play(v, source, item, lv_tick_get());
    } else if(action >= TAB_BASE && action < TAB_BASE+RADIO_SOURCE_COUNT) {
        radio_source_t source = (radio_source_t)(action-TAB_BASE);
        if(source <= RADIO_WEB) {
            v->radio_tab=source; v->page=PAGE_RADIO;
            v->favorites_open=v->favorites_edit=false;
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
        case WEB_PLAY:
            if(v->web_real && v->web && v->web->has_selection)
                view_play(v,RADIO_WEB,v->web->selected,lv_tick_get());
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
        case DIRECTORY_OPEN:
            v->directory_open=!v->directory_open;
            if(v->directory_open) directory_submit(v);
            break;
        case DIRECTORY_EDIT:
            ui_form_open(&v->form,FORM_NAME,directory_labels[v->directory_filter],directory_filter_result,v);
            break;
        case DIRECTORY_FILTERS:
            if(v->directory_values) v->directory_values=false;
            else v->directory_filters=!v->directory_filters;
            break;
        case DIRECTORY_SORT:
            v->directory_query.popular=!v->directory_query.popular;
            v->directory_query.cursor[0]=0;
            v->directory_query.logo_station[0]=0;
            directory_submit(v);
            break;
        case DIRECTORY_CLEAR:
            v->directory_query=(web_directory_query_t){0};
            v->directory_values=false;
            directory_submit(v);
            break;
        case DIRECTORY_FIRST:
            v->directory_query.cursor[0]=0;
            v->directory_query.logo_station[0]=0;
            directory_submit(v);
            break;
        case DIRECTORY_NEXT:
            if(!v->directory_busy && v->directory_page.cursor[0]) {
                strcpy(v->directory_query.cursor,v->directory_page.cursor);
                v->directory_query.logo_station[0]=0;
                directory_submit(v);
            }
            break;
        case DIRECTORY_PLAY:
            if(app_runtime_feature_available(v->application,APP_FEATURE_DIRECTORY_PLAY) && !v->directory_busy &&
               v->directory_selected<v->directory_page.count &&
               !v->player.owned && !v->player.queued && v->player.status==PLAYER_STOPPED) {
                const web_directory_station_t *station=&v->directory_page.stations[v->directory_selected];
                if(app_runtime_directory_play(v->application,station,lv_tick_get(),(app_play_guard_t){
                    .web_network_busy=v->cellular_available &&
                        (v->cellular.busy || app_runtime_cellular_pending(v->application))}))
                    strcpy(v->directory_playing,station->name);
            }
            break;
        case WEB_ITALIA: case WEB_ROMA:
            if(v->web_list) v->web_scroll[v->web_roma]=lv_obj_get_scroll_y(v->web_list);
            v->web_roma=action==WEB_ROMA;
            v->web_list=NULL;
            break;
        case WEB_PREV: case WEB_NEXT:
            if(v->web) {
                unsigned *page=&v->web_page[v->web_roma];
                unsigned count=web_catalog_count(v->web,v->web_roma);
                if(action==WEB_PREV && *page) --*page;
                if(action==WEB_NEXT && (*page+1)*WEB_PAGE_SIZE<count) ++*page;
                v->web_scroll[v->web_roma]=0; v->web_list=NULL;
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
            memset(&v->eq.curve[v->eq_profile],0,sizeof(eq_curve_t));
            app_runtime_equalizer(v->application,v->eq);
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
            if(v->cd_status.state==CD_DVD_READY) view_play(v,RADIO_CD,cd_dvd_request(v->cd_status.disc_generation,v->cd_status.dvd_title),lv_tick_get());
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
            view_play(v,RADIO_FM,
                fm_request(v->fm_draft,action==FM_SEEK_DOWN?-1:action==FM_SEEK_UP?1:0),lv_tick_get());
            break;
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
static void btn(lv_obj_t *parent, const char *text, int x, int y, int w, int h, bool active, intptr_t action)
{
    ui_button(parent, text, x, y, w, h, active, on_action, action);
}
static lv_obj_t *cd_button(lv_obj_t *parent,const char *text,int x,int y,int w,int h,
                            bool selected,intptr_t action)
{
    lv_obj_t *button=ui_button(parent,text,x,y,w,h,selected,NULL,0);
    /* Transport controls act on press; TOC rows keep CLICKED for scrolling. */
    lv_obj_add_event_cb(button,on_action,LV_EVENT_PRESSED,(void *)action);
    return button;
}
static void video_touch(lv_event_t *event)
{
    radio_view_t *v=lv_event_get_user_data(event);
    lv_point_t point;
    lv_indev_get_point(lv_event_get_indev(event),&point);
    cd_command_t command;
    if(v->video_controls && point.x<200 && point.y<88) { app_runtime_stop(v->application,lv_tick_get()); return; }
    if(v->video_controls && point.y>=414 && point.y<=458 && point.x>=64 && point.x<=960) {
        unsigned percent=(unsigned)(point.x-64)*100/896;
        command=(cd_command_t)(CD_CMD_VIDEO_PERCENT_FIRST+percent);
    } else if(!v->video_controls || point.y<502) {
        command=v->video_controls?CD_CMD_VIDEO_HIDE:CD_CMD_VIDEO_SHOW;
    } else if(point.x<256) command=CD_CMD_SEEK_BACK;
    else if(point.x<512) command=v->sd_play.paused?CD_CMD_RESUME:CD_CMD_PAUSE;
    else if(point.x<768) command=CD_CMD_SEEK_FORWARD;
    else { app_runtime_stop(v->application,lv_tick_get()); return; }
    if(app_runtime_media_command(v->application,RADIO_SD,command,lv_tick_get())) {
        if(command==CD_CMD_VIDEO_SHOW) v->video_controls=true;
        if(command==CD_CMD_VIDEO_HIDE) v->video_controls=false;
    }
}
static void sd_row(lv_event_t *event)
{
    lv_obj_t *target=lv_event_get_target_obj(event);
    radio_view_t *v=lv_obj_get_user_data(lv_obj_get_screen(target));
    unsigned request=(unsigned)(uintptr_t)lv_obj_get_user_data(target);
    unsigned item=request&(SD_MAX_FILES-1);
    if((request>>11)==(v->sd_status.generation&0x1fffffu) && item<v->sd_status.count && (v->sd_status.state==SD_READY || v->sd_status.state==SD_CANCELLED))
        view_play(v,RADIO_SD,sd_item_request(v->sd_status.generation,item),lv_tick_get());
    v->dirty=true;
}
static void sd_fill(radio_view_t *v)
{
    if(!v->sd_list) return;
    int32_t y=lv_obj_get_scroll_y(v->sd_list); unsigned first=y>0?(unsigned)y/64:0;
    app_sd_page_t published;
    app_runtime_sd_request_page(v->application,first);
    if(!app_runtime_sd_page(v->application,first,&published)) {
        v->sd_page_pending=true;
        for(unsigned i=0;i<7;++i)
            lv_obj_add_flag(lv_obj_get_child(v->sd_list,(int32_t)i+1),LV_OBJ_FLAG_HIDDEN);
        return;
    }
    v->sd_page_pending=false;
    sd_snapshot_t catalog=published.catalog;
    const sd_item_t *page=published.items;
    v->sd_status=catalog;
    for(unsigned i=0;i<7;++i) {
        lv_obj_t *row=lv_obj_get_child(v->sd_list,(int32_t)i+1);
        unsigned item=first+i; const char *path=page[i].path;
        if(!path[0]) { lv_obj_add_flag(row,LV_OBJ_FLAG_HIDDEN); continue; }
        lv_obj_remove_flag(row,LV_OBJ_FLAG_HIDDEN); lv_obj_set_pos(row,0,(int32_t)item*64);
        lv_obj_set_user_data(row,(void *)(uintptr_t)sd_item_request(catalog.generation,item));
        bool playing=v->player.source==RADIO_SD && v->player.owned && v->sd_play.item==item;
        if(playing) {
            memcpy(v->sd_play_path,page[i].path,sizeof(v->sd_play_path));
            v->sd_play_path[sizeof(v->sd_play_path)-1]=0;
            v->sd_play_path_item=item;
            v->sd_play_path_generation=catalog.generation;
        }
        bool selected=v->sd_selection_valid && v->sd_selection==sd_item_request(catalog.generation,item);
        lv_obj_set_style_border_width(row,selected?2:0,0);
        lv_obj_set_style_border_color(row,lv_color_hex(UI_LINE),0);
        lv_obj_set_style_bg_color(row,lv_color_hex(playing?UI_ACCENT:UI_SURFACE),0);
        const char *name=strrchr(path,'/'); name=name?name+1:path;
        lv_label_set_text(lv_obj_get_child(row,0),name); lv_label_set_text(lv_obj_get_child(row,1),path);
        if(v->sd_status.state==SD_SCANNING) lv_obj_add_state(row,LV_STATE_DISABLED); else lv_obj_remove_state(row,LV_STATE_DISABLED);
    }
}
static void sd_scroll_event(lv_event_t *event) { sd_fill(lv_event_get_user_data(event)); }
static void home(lv_obj_t *body,radio_view_t *v)
{
    ui_text(body,"Scegli una sorgente",0,0,900,&radio_font_28,UI_INK);
    ui_text(body,"Tocca per esplorare",0,42,900,&radio_font_21,UI_MUTED);
    for(unsigned col=0;col<2;++col) {
        int x=(int)col*500;
        lv_obj_t *card=ui_panel(body,x,92,476,224,UI_SURFACE);
        lv_obj_set_style_radius(card,16,0);
        lv_obj_set_style_border_width(card,1,0);
        lv_obj_set_style_border_color(card,lv_color_hex(UI_LINE),0);
        btn(card,col?"♫  Musica":"◉  Radio",20,18,436,56,false,col?GO_MUSIC:GO_RADIO);
        ui_text(card,col?"CD e microSD":"FM, DAB e Web",24,92,400,&radio_font_21,UI_MUTED);
        if(col) {
            btn(card,"CD/DVD",20,152,206,48,false,TAB_BASE+RADIO_CD);
            btn(card,"microSD",240,152,216,48,false,TAB_BASE+RADIO_SD);
        } else {
            btn(card,"FM",20,152,132,48,false,TAB_BASE+RADIO_FM);
            btn(card,"DAB",164,152,144,48,false,TAB_BASE+RADIO_DAB);
            btn(card,"Web",320,152,136,48,false,TAB_BASE+RADIO_WEB);
        }
    }
    ui_text(body,"Aprire una sorgente non avvia la riproduzione.",0,318,976,&radio_font_18,UI_MUTED);
    if(v->resume_available) btn(body,"Riprendi ultima pagina (senza audio)",0,378,530,52,false,GO_RESUME);
}
static void carousel_action(void *context,unsigned index,bool activate)
{
    radio_view_t *v=context;
    v->focus[v->radio_tab]=index;
    if(activate) {
        unsigned item=index;
        if(v->fm_real && v->radio_tab==RADIO_FM && index<v->catalog->sources[RADIO_FM].count)
            item=fm_request(v->catalog->sources[RADIO_FM].items[index].frequency_khz,0);
        view_play(v,v->radio_tab,item,lv_tick_get());
        v->dirty=true;
    }
}
static void fm_slider_event(lv_event_t *event)
{
    radio_view_t *v=lv_event_get_user_data(event);
    lv_obj_t *slider=lv_event_get_target_obj(event);
    unsigned khz=FM_MIN_KHZ+(unsigned)lv_slider_get_value(slider)*FM_STEP_KHZ;
    v->fm_draft=khz;
    if(v->fm_slider_label)
        lv_label_set_text_fmt(v->fm_slider_label,"%u,%02u MHz",khz/1000,(khz%1000)/10);
    if(lv_event_get_code(event)!=LV_EVENT_RELEASED) return;
    if(v->player.status==PLAYER_STARTING || v->player.status==PLAYER_STOPPING ||
       v->player.status==PLAYER_FAULT) return;
    unsigned nearest=0,best=FM_NEAR_RADIUS_KHZ+1;
    const radio_collection_t *stations=&v->catalog->sources[RADIO_FM];
    for(unsigned i=0;i<stations->count;++i) {
        unsigned candidate=stations->items[i].frequency_khz;
        unsigned distance=candidate>khz?candidate-khz:khz-candidate;
        if(distance<best) { nearest=candidate; best=distance; }
    }
    unsigned item=best<=FM_NEAR_RADIUS_KHZ?fm_request(nearest,0):fm_request(khz,2);
    (void)view_play(v,RADIO_FM,item,lv_tick_get());
    v->dirty=true;
}
static void display_slider_event(lv_event_t *event)
{
    radio_view_t *v=lv_event_get_user_data(event);
    lv_obj_t *slider=lv_event_get_target_obj(event);
    unsigned step=(unsigned)lv_slider_get_value(slider);
    unsigned percent=step?70+step*10:0;
    if(percent==v->brightness) return;
    v->brightness=percent;
    if(v->display_slider_label)
        lv_label_set_text_fmt(v->display_slider_label,"Luminosita: livello %u/4",step+1);
    app_runtime_display(v->application,percent,v->timeout_seconds);
}
static lv_obj_t *radio_slider(lv_obj_t *parent,int y,int maximum,int value,
                              lv_event_cb_t changed,radio_view_t *view)
{
    lv_obj_t *slider=lv_slider_create(parent);
    lv_obj_set_pos(slider,24,y);
    lv_obj_set_size(slider,928,18);
    lv_slider_set_range(slider,0,maximum);
    lv_slider_set_value(slider,value,LV_ANIM_OFF);
    lv_obj_set_style_bg_color(slider,lv_color_hex(UI_LINE),LV_PART_MAIN);
    lv_obj_set_style_bg_color(slider,lv_color_hex(UI_ACCENT),LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(slider,lv_color_hex(UI_FOCUS),LV_PART_KNOB);
    lv_obj_set_style_pad_all(slider,18,LV_PART_KNOB);
    lv_obj_add_event_cb(slider,changed,LV_EVENT_VALUE_CHANGED,view);
    return slider;
}
static void eq_slider_event(lv_event_t *event)
{
    radio_view_t *v=lv_event_get_user_data(event);
    lv_obj_t *slider=lv_event_get_target_obj(event);
    for(unsigned i=0;i<EQ_BANDS;++i) if(v->eq_sliders[i]==slider) {
        int gain=lv_slider_get_value(slider)-EQ_GAIN_LIMIT_DB;
        v->eq.curve[v->eq_profile].db[i]=(int8_t)gain;
        lv_label_set_text_fmt(v->eq_labels[i],"%d dB",gain);
        app_runtime_equalizer(v->application,v->eq);
        break;
    }
}
static void audio_settings(radio_view_t *v,lv_obj_t *body)
{
    bool external=v->eq.route==3;
    bool wired=v->sensed_jack || v->manual_jack;
    bool tuner=v->player.status==PLAYER_PLAYING &&
        (v->player.source==RADIO_FM || v->player.source==RADIO_DAB);
    bool accessory=wired || (v->bt_ready && !tuner);
    btn(body,!external && accessory?"Speaker interni   -   Al ritorno":"Speaker interni",
        0,94,450,46,!external && !accessory,EQ_SPEAKER);
    btn(body,external && accessory?"Speaker esterni   -   Al ritorno":"Speaker esterni",
        0,148,450,46,external && !accessory,EQ_AUTO);
    btn(body,v->jack_detect?(wired?"Cuffie jack   -   Inserite":"Cuffie jack   -   Scollegate"):
        "Cuffie jack   -   Manuale",0,202,450,46,wired,EQ_WIRED_PROFILE);
    lv_obj_t *bt=ui_button(body,v->bt_ready?"Bluetooth   -   Connesso":"Bluetooth   -   Non connesso",
        0,256,450,46,v->bt_ready && !wired && !tuner,on_action,EQ_BT);
    if(!v->bt_ready) lv_obj_add_state(bt,LV_STATE_DISABLED);
    const char *active=v->player.status!=PLAYER_PLAYING?"Ascolto fermo":
        v->output_state==AUDIO_OUTPUT_BT_ACTIVE?"In uso: Bluetooth":
        v->output_state==AUDIO_OUTPUT_BT_ERROR?"Errore Bluetooth":
        v->output_state==AUDIO_OUTPUT_EXTERNAL?"In uso: speaker esterni":
        v->output_state==AUDIO_OUTPUT_JACK?"In uso: cuffie jack":
        v->output_state==AUDIO_OUTPUT_INTERNAL?"In uso: speaker interni":"";
    ui_text(body,active,0,305,465,&radio_font_18,UI_INK);
}
static void equalizer_settings(radio_view_t *v,lv_obj_t *body)
{
    static const char *const names[]={"80 Hz","250 Hz","1 kHz","4 kHz","10 kHz"};
    static const char *const profiles[]={"Speaker","Cuffie cablate","Bluetooth"};
    ui_text(body,"Equalizzatore",0,8,485,&radio_font_28,UI_INK);
    const char *saved=v->save_state==UI_SAVE_UNCONFIRMED?"Salvataggio curve non confermato":
        v->save_state==UI_SAVE_RUNNING || v->save_state==UI_SAVE_DIRTY?"Salvataggio curve in corso…":"";
    if(*saved) ui_text(body,saved,516,13,454,&radio_font_18,UI_MUTED);
    for(unsigned i=0;i<EQ_OUTPUT_COUNT;++i) {
        lv_obj_t *profile=ui_button(body,profiles[i],(int)i*162,50,154,44,
            v->eq_profile==(eq_output_t)i,on_action,EQ_VIEW_SPEAKER+i);
        lv_obj_set_style_text_font(lv_obj_get_child(profile,0),&radio_font_18,0);
    }
    for(unsigned i=0;i<EQ_BANDS;++i) {
        int x=8+(int)i*96;
        ui_text(body,names[i],x,104,90,&radio_font_18,UI_INK);
        int gain=v->eq.curve[v->eq_profile].db[i];
        lv_obj_t *slider=radio_slider(body,140,2*EQ_GAIN_LIMIT_DB,
            gain+EQ_GAIN_LIMIT_DB,eq_slider_event,v);
        lv_obj_set_pos(slider,x+23,140);
        lv_obj_set_size(slider,20,115);
        v->eq_sliders[i]=slider;
        v->eq_labels[i]=ui_text(body,"",x,264,90,&radio_font_18,UI_INK);
        lv_label_set_text_fmt(v->eq_labels[i],"%d dB",gain);
    }
    btn(body,"Azzera",0,288,190,42,false,EQ_RESET);
    personal_presets_render(v,body);
    const char *status="FM/DAB: scegli la curva prima di Play";
    if(v->player.status==PLAYER_PLAYING) {
        switch(v->player.source) {
        case RADIO_FM: case RADIO_DAB:
            status=v->tuner_pcm_active?"FM/DAB: percorso PCM di collaudo":"FM/DAB: curva al prossimo Play";
            break;
        case RADIO_SD: status="microSD: uscita automatica"; break;
        case RADIO_BROWSER: status="Browser: uscita automatica, EQ escluso"; break;
        case RADIO_CD: status="CD: scelta applicata durante Play"; break;
        default: status="Web: scelta applicata durante Play"; break;
        }
    }
    ui_text(body,status,0,336,470,&radio_font_18,UI_MUTED);
}
static void directory_row_flag(lv_obj_t *row,const char *country)
{
    const lv_image_dsc_t *flag=ui_country_flag(country);
    if(!flag) return;
    lv_obj_t *image=lv_image_create(row);
    lv_image_set_src(image,flag);
    lv_obj_align(image,LV_ALIGN_LEFT_MID,8,0);
    lv_obj_remove_flag(image,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *label=lv_obj_get_child(row,0);
    lv_obj_set_width(label,lv_pct(80));
}
static void directory_page(radio_view_t *v,lv_obj_t *body)
{
    btn(body,"Catalogo",808,0,160,48,false,DIRECTORY_OPEN);
    btn(body,"Cerca",0,58,140,44,false,DIRECTORY_FIELD_BASE+WEB_FILTER_NAME);
    btn(body,"Filtri",156,58,140,44,v->directory_filters,DIRECTORY_FILTERS);
    btn(body,v->directory_query.popular?"Popolarità":"Nome",312,58,160,44,false,DIRECTORY_SORT);
    btn(body,"Azzera filtri",488,58,170,44,false,DIRECTORY_CLEAR);
    const web_directory_page_t *page=&v->directory_page;
    if(v->directory_filters && v->directory_values) {
        unsigned facet=v->directory_filter-WEB_FILTER_COUNTRY;
        ui_text(body,directory_labels[v->directory_filter],0,110,760,&radio_font_18,UI_INK);
        lv_obj_t *list=ui_panel(body,0,140,568,154,UI_PAPER);
        lv_obj_add_flag(list,LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scroll_dir(list,LV_DIR_VER);
        for(unsigned i=0;i<page->facet_count[facet];++i) {
            char label[128];
            snprintf(label,sizeof(label),"%s (%u)",page->facets[facet][i].value,page->facets[facet][i].count);
            lv_obj_t *row=ui_button(list,label,0,(int)i*48,546,44,false,on_action,DIRECTORY_VALUE_BASE+i);
            lv_label_set_long_mode(lv_obj_get_child(row,0),LV_LABEL_LONG_DOT);
            if(facet==0) directory_row_flag(row,page->facets[facet][i].value);
        }
        btn(body,"Inserisci valore",0,310,250,48,false,DIRECTORY_EDIT);
        btn(body,"Stop",788,310,180,48,false,STOP);
        return;
    }
    if(v->directory_filters) {
        for(unsigned i=1;i<WEB_FILTER_COUNT;++i) {
            char label[144];
            snprintf(label,sizeof(label),"%s%s%s",directory_labels[i],
                     v->directory_query.filter[i][0]?" · ":"",v->directory_query.filter[i]);
            lv_obj_t *button=ui_button(body,label,(int)((i-1)%3)*324,116+(int)((i-1)/3)*55,
                                      312,46,false,on_action,DIRECTORY_FIELD_BASE+i);
            lv_label_set_long_mode(lv_obj_get_child(button,0),LV_LABEL_LONG_DOT);
        }
        btn(body,"Stop",788,310,180,48,false,STOP);
        return;
    }
    char summary[160];
    if(v->directory_busy) strcpy(summary,"Ricerca in corso…");
    else if(page->status==WEB_DIRECTORY_PENDING) strcpy(summary,"Catalogo in aggiornamento");
    else if(page->status==WEB_DIRECTORY_REFRESH) strcpy(summary,"Catalogo aggiornato. Torna alla prima pagina.");
    else if(page->status!=WEB_DIRECTORY_READY)
        strcpy(summary,page->count?"Ultima pagina disponibile":"Catalogo temporaneamente indisponibile");
    else snprintf(summary,sizeof(summary),"%u emittenti%s%s",page->total,
                  page->query.filter[0][0]?" · ":"",page->query.filter[0]);
    ui_text(body,summary,0,110,976,&radio_font_18,UI_MUTED);
    lv_obj_t *list=ui_panel(body,0,140,568,154,UI_PAPER);
    lv_obj_add_flag(list,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(list,LV_DIR_VER);
    for(unsigned i=0;i<page->count;++i) {
        char label[268];
        snprintf(label,sizeof(label),"%s  %s",page->stations[i].country,page->stations[i].name);
        lv_obj_t *row=ui_button(list,label,0,(int)i*48,546,44,v->directory_selected==i,
                                on_action,DIRECTORY_ROW_BASE+i);
        lv_label_set_long_mode(lv_obj_get_child(row,0),LV_LABEL_LONG_DOT);
        directory_row_flag(row,page->stations[i].country);
    }
    btn(body,"Prima pagina",0,310,176,48,false,DIRECTORY_FIRST);
    lv_obj_t *next=ui_button(body,"Successive",392,310,176,48,false,on_action,DIRECTORY_NEXT);
    if(!page->cursor[0] || v->directory_busy) lv_obj_add_state(next,LV_STATE_DISABLED);
    if(v->directory_selected<page->count) {
        const web_directory_station_t *station=&page->stations[v->directory_selected];
        ui_text(body,station->name,596,150,360,&radio_font_28,UI_INK);
        if(page->logo_size && !strcmp(station->id,page->logo_station)) {
            v->station_image=(lv_image_dsc_t){.header={.magic=LV_IMAGE_HEADER_MAGIC,.cf=LV_COLOR_FORMAT_RAW_ALPHA,
                .w=page->logo_width,.h=page->logo_height},.data_size=page->logo_size,.data=page->logo};
            lv_obj_t *img=lv_image_create(body);
            lv_image_set_src(img,&v->station_image);
            lv_image_set_pivot(img,0,0);
            unsigned side=page->logo_width>page->logo_height?page->logo_width:page->logo_height;
            lv_image_set_scale(img,256*64/side); lv_obj_set_pos(img,596,222);
        }
    }
    lv_obj_t *play=ui_button(body,"Ascolta",596,310,172,48,false,on_action,DIRECTORY_PLAY);
    if(v->directory_selected>=page->count || v->player.owned || v->player.queued ||
       v->player.status!=PLAYER_STOPPED || v->directory_busy || !app_runtime_feature_available(v->application,APP_FEATURE_DIRECTORY_PLAY))
        lv_obj_add_state(play,LV_STATE_DISABLED);
    btn(body,"Stop",788,310,180,48,false,STOP);
}
static void source_page(radio_view_t *v, lv_obj_t *body)
{
    bool radio=v->page==PAGE_RADIO;
    radio_source_t source=explored(v);
    unsigned begin=radio?RADIO_FM:RADIO_CD,end=radio?RADIO_WEB:RADIO_SD;
    for(unsigned i=begin;i<=end;++i)
        btn(body,i==RADIO_CD?"CD/DVD":radio_source_name((radio_source_t)i),
            (int)(i-begin)*152,0,140,48,source==(radio_source_t)i,TAB_BASE+i);
    const app_player_snapshot_t *p=&v->player;
    if(radio && v->favorites_open) { personal_favorites_render(v,body); return; }
    if(source==RADIO_WEB && v->web) {
        if(v->directory_open && app_runtime_feature_available(v->application,APP_FEATURE_DIRECTORY)) { directory_page(v,body); return; }
        personal_favorite_controls(v,body);
        const web_catalog_t *c=v->web;
        if(app_runtime_feature_available(v->application,APP_FEATURE_DIRECTORY)) btn(body,"Esplora",456,0,160,48,false,DIRECTORY_OPEN);
        btn(body,"Italia",632,0,160,48,!v->web_roma,WEB_ITALIA);
        btn(body,"Roma",808,0,160,48,v->web_roma,WEB_ROMA);
        unsigned count=web_catalog_count(c,v->web_roma);
        unsigned page=v->web_page[v->web_roma];
        char summary[128];
        snprintf(summary,sizeof(summary),"%u emittenti%s",count,
            v->web_roma?" - selezione iniziale, non esaustiva":" - snapshot della directory, non esaustivo");
        ui_text(body,summary,0,58,976,&radio_font_18,UI_MUTED);
        if(!count) {
            const char *message=c->status==WEB_ABSENT?"Catalogo non disponibile":
                c->status==WEB_INVALID?"Catalogo non valido":
                v->web_roma?"Nessuna emittente nella selezione Roma":"Catalogo vuoto";
            ui_text(body,message,16,130,600,&radio_font_28,UI_INK);
            ui_text(body,"Aggiornare il catalogo insieme all'app dal PC.",16,182,600,&radio_font_18,UI_MUTED);
        } else {
            v->web_list=ui_panel(body,0,88,568,206,UI_PAPER);
            lv_obj_add_flag(v->web_list,LV_OBJ_FLAG_SCROLLABLE);
            lv_obj_set_scroll_dir(v->web_list,LV_DIR_VER);
            lv_obj_set_scrollbar_mode(v->web_list,LV_SCROLLBAR_MODE_AUTO);
            for(unsigned i=0;i<WEB_PAGE_SIZE && page*WEB_PAGE_SIZE+i<count;++i) {
                const web_station_t *s=web_catalog_at(c,v->web_roma,page*WEB_PAGE_SIZE+i);
                bool selected=c->has_selection && s==&c->stations[c->selected];
                lv_obj_t *row=ui_button(v->web_list,s->name,0,(int)i*60,548,54,selected,on_action,WEB_ROW_BASE+i);
                lv_obj_t *label=lv_obj_get_child(row,0);
                lv_label_set_long_mode(label,LV_LABEL_LONG_DOT);
                lv_obj_set_height(label,26); lv_obj_center(label);
            }
            lv_obj_scroll_to_y(v->web_list,v->web_scroll[v->web_roma],LV_ANIM_OFF);
            lv_obj_t *prev=ui_button(body,"Precedenti",0,310,172,48,false,on_action,WEB_PREV);
            lv_obj_t *next=ui_button(body,"Successive",396,310,172,48,false,on_action,WEB_NEXT);
            if(!page) lv_obj_add_state(prev,LV_STATE_DISABLED);
            if((page+1)*WEB_PAGE_SIZE>=count) lv_obj_add_state(next,LV_STATE_DISABLED);
            char position[48]; snprintf(position,sizeof(position),"%u / %u",page+1,(count+WEB_PAGE_SIZE-1)/WEB_PAGE_SIZE);
            ui_text(body,position,224,324,164,&radio_font_18,UI_MUTED);
        }
        const web_station_t *selected=c->has_selection?&c->stations[c->selected]:NULL;
        if(selected) station_image(v,body,selected->id,NULL,897,86,56);
        ui_text(body,selected?"Emittente selezionata":"Tocca per selezionare",596,94,296,&radio_font_18,UI_MUTED);
        lv_obj_t *name=ui_text(body,selected?selected->name:"Esplora il catalogo",596,124,368,&radio_font_28,UI_INK);
        lv_obj_set_height(name,68); lv_label_set_long_mode(name,LV_LABEL_LONG_DOT);
        ui_text(body,selected?(selected->directory_ok?"Directory: controllo positivo":"Directory: controllo non positivo"):
            "Scorri l'elenco per esplorare.",596,202,368,&radio_font_18,UI_MUTED);
        if(v->web_real) {
            bool supported=selected && (!strncmp(selected->url,"http://",7) || !strncmp(selected->url,"https://",8));
            lv_obj_t *play=ui_button(body,"Ascolta",596,310,172,48,false,on_action,WEB_PLAY);
            if(!supported) lv_obj_add_state(play,LV_STATE_DISABLED);
            btn(body,"Stop",788,310,172,48,false,STOP);
        } else ui_text(body,"Ascolto Web non disponibile",596,320,368,&radio_font_18,UI_INK);
        return;
    }
    if(source==RADIO_SD && app_runtime_media_available(v->application,RADIO_SD)) {
        sd_snapshot_t *s=&v->sd_status; sd_play_snapshot_t *play=&v->sd_play;
        const char *state=s->state==SD_IDLE?"Apri microSD":s->state==SD_SCANNING?"Ricerca file...":
            s->state==SD_ABSENT?"microSD assente":s->state==SD_ERROR?"Errore di lettura":
            s->state==SD_CANCELLED?"Scansione annullata":"microSD pronta";
        char summary[128]; snprintf(summary,sizeof(summary),"%s · %u file%s",state,s->count,s->truncated?" (limite 2048)":"");
        ui_text(body,summary,0,56,570,&radio_font_21,UI_INK);
        v->sd_list=ui_panel(body,0,94,540,266,UI_PAPER);
        lv_obj_add_flag(v->sd_list,LV_OBJ_FLAG_SCROLLABLE); lv_obj_set_scroll_dir(v->sd_list,LV_DIR_VER);
        lv_obj_set_scrollbar_mode(v->sd_list,LV_SCROLLBAR_MODE_AUTO);
        lv_obj_t *extent=lv_obj_create(v->sd_list); lv_obj_remove_style_all(extent);
        lv_obj_set_size(extent,1,1); lv_obj_set_pos(extent,0,s->count?(int32_t)s->count*64-1:0);
        for(unsigned i=0;i<7;++i) {
            lv_obj_t *row=lv_obj_create(v->sd_list); lv_obj_set_size(row,516,60);
            lv_obj_remove_flag(row,LV_OBJ_FLAG_SCROLLABLE); lv_obj_add_flag(row,LV_OBJ_FLAG_CLICKABLE);
            lv_obj_set_style_pad_all(row,4,0); lv_obj_set_style_border_width(row,0,0);
            lv_obj_t *title=ui_text(row,"",4,0,492,&radio_font_21,UI_INK);
            lv_obj_set_height(title,26); lv_label_set_long_mode(title,LV_LABEL_LONG_DOT);
            lv_obj_t *path=ui_text(row,"",4,27,492,&radio_font_18,UI_MUTED);
            lv_obj_set_height(path,23); lv_label_set_long_mode(path,LV_LABEL_LONG_DOT);
            lv_obj_add_event_cb(row,sd_row,LV_EVENT_CLICKED,NULL);
        }
        lv_obj_update_layout(v->sd_list);
        lv_obj_scroll_to_y(v->sd_list,v->sd_scroll,LV_ANIM_OFF);
        sd_fill(v); lv_obj_add_event_cb(v->sd_list,sd_scroll_event,LV_EVENT_SCROLL,v);
        bool failed=p->source==RADIO_SD && play->failed;
        const char *play_status=!failed?"Speaker interni":
            play->video_error==SD_VIDEO_ERROR_RUNTIME?"Player video non disponibile":
            play->video_error==SD_VIDEO_ERROR_PLAYBACK?"Errore riproduzione video":"Errore file / supporto";
        ui_text(body,play_status,580,56,380,&radio_font_18,failed?UI_INK:UI_MUTED);
        char position[96]; snprintf(position,sizeof(position),"%u:%02u / %u:%02u",play->elapsed/60,play->elapsed%60,play->duration/60,play->duration%60);
        ui_text(body,position,580,88,380,&radio_font_21,UI_INK);
        bool playing=p->source==RADIO_SD && (p->status==PLAYER_PLAYING || p->status==PLAYER_STARTING);
        lv_obj_t *pause=cd_button(body,play->paused?"Riprendi":"Pausa",580,130,118,48,false,play->paused?SD_RESUME:SD_PAUSE);
        if(!playing) lv_obj_add_state(pause,LV_STATE_DISABLED);
        btn(body,"Stop",706,130,118,48,false,STOP);
        lv_obj_t *scan=cd_button(body,s->state==SD_SCANNING?"Annulla":"Rileggi",832,130,128,48,false,s->state==SD_SCANNING?SD_CANCEL:SD_SCAN);
        if(playing) lv_obj_add_state(scan,LV_STATE_DISABLED);
        const char *labels[]={"|‹","‹‹ 10s","10s ››","›|"};
        const intptr_t actions[]={SD_PREVIOUS,SD_SEEK_BACK,SD_SEEK_FORWARD,SD_NEXT};
        for(unsigned i=0;i<4;++i) { lv_obj_t *b=cd_button(body,labels[i],580+(int)i*96,190,88,48,false,actions[i]); if(!playing) lv_obj_add_state(b,LV_STATE_DISABLED); }
        lv_obj_t *repeat=cd_button(body,play->repeat?"Ripeti 1 ON":"Ripeti 1",580,250,180,48,play->repeat,SD_REPEAT);
        lv_obj_t *shuffle=cd_button(body,play->shuffle?"Casuale ON":"Casuale",772,250,188,48,play->shuffle,SD_SHUFFLE);
        if(!playing) { lv_obj_add_state(repeat,LV_STATE_DISABLED); lv_obj_add_state(shuffle,LV_STATE_DISABLED); }
        ui_text(body,s->skipped?"Alcuni percorsi troppo lunghi":"Ripeti 1 = brano corrente",580,316,380,&radio_font_18,UI_MUTED);
        return;
    }
    if(source==RADIO_CD && app_runtime_media_available(v->application,RADIO_CD)) {
        cd_snapshot_t *s=&v->cd_status;
        if(s->state==CD_DVD_OPENING || s->state==CD_DVD_CANCELLED ||
           s->state==CD_DVD_RUNTIME_ERROR || s->state==CD_DVD_READ_ERROR || s->state==CD_DRIVE_ERROR) {
            bool opening=s->state==CD_DVD_OPENING;
            const char *message=opening?"Apertura DVD...":
                s->state==CD_DVD_RUNTIME_ERROR?"Player DVD non disponibile":
                s->state==CD_DVD_READ_ERROR?"DVD illeggibile o non supportato":
                s->state==CD_DRIVE_ERROR?"Lettore CD/DVD non disponibile":"Apertura DVD annullata";
            ui_text(body,message,0,56,540,&radio_font_21,UI_INK);
            btn(body,opening?"Stop":"Rileggi disco",0,130,224,52,false,opening?STOP:DVD_RETRY);
            if(s->state!=CD_DRIVE_ERROR) btn(body,"Espelli",248,130,160,52,false,CD_EJECT);
            return;
        }
        if(s->state==CD_DVD_READY) {
            bool opening=p->source==RADIO_CD && p->status==PLAYER_STARTING;
            bool failed=p->source==RADIO_CD && v->sd_play.failed;
            const char *message=opening?"Apertura DVD...":
                !failed?"DVD-Video":v->sd_play.video_error==SD_VIDEO_ERROR_RUNTIME?
                "Player DVD non disponibile":"Errore riproduzione DVD";
            ui_text(body,message,0,56,540,&radio_font_21,UI_INK);
            btn(body,opening?"Stop":"Riproduci film",0,130,224,52,false,opening?STOP:DVD_PLAY);
            btn(body,"Espelli",248,130,160,52,false,CD_EJECT);
            return;
        }
        const char *state=s->state==CD_IDLE?"Apri CD per leggere il disco":
            s->state==CD_READING?"Lettura disco in corso...":
            s->state==CD_ABSENT?"Nessun disco":
            s->state==CD_WAITING?"Lettore non pronto: attesa disco...":
            s->state==CD_EJECTING?"Espulsione in corso...":
            s->state==CD_ERROR?"Disco illeggibile o non supportato":"Disco audio pronto";
        ui_text(body,state,0,56,560,&radio_font_21,UI_INK);
        if(s->count) {
            v->cd_list=ui_panel(body,0,94,540,266,UI_PAPER);
            lv_obj_add_flag(v->cd_list,LV_OBJ_FLAG_SCROLLABLE);
            lv_obj_set_scroll_dir(v->cd_list,LV_DIR_VER);
            lv_obj_set_scrollbar_mode(v->cd_list,LV_SCROLLBAR_MODE_AUTO);
            for(unsigned i=0;i<s->count;++i) {
                char label[150]; snprintf(label,sizeof(label),"%s%02u  %s  %u:%02u",
                    s->titles[i][0]?"":"Traccia ",
                    s->tracks[i],s->titles[i],s->durations[i]/60,s->durations[i]%60);
                lv_obj_t *row=ui_button(v->cd_list,label,0,(int)i*54,516,50,
                    p->source==RADIO_CD && s->track==s->tracks[i] && p->status==PLAYER_PLAYING,
                    on_action,CD_ROW_BASE+i);
                lv_obj_t *title=lv_obj_get_child(row,0);
                lv_obj_set_height(title,28); lv_label_set_long_mode(title,LV_LABEL_LONG_DOT);
            }
            lv_obj_scroll_to_y(v->cd_list,v->cd_scroll,LV_ANIM_OFF);
        }
        bool playing=p->source==RADIO_CD && (p->status==PLAYER_PLAYING || p->status==PLAYER_STARTING);
        if(!s->count) ui_text(body,"Inserisci un CD audio o un DVD-Video.",0,170,540,&radio_font_18,UI_MUTED);
        ui_text(body,"Speaker interni",580,56,380,&radio_font_18,UI_MUTED);
        char position[96]; snprintf(position,sizeof(position),"Traccia %02u  %u:%02u / %u:%02u",
            s->track,s->elapsed/60,s->elapsed%60,s->duration/60,s->duration%60);
        ui_text(body,position,580,88,380,&radio_font_21,UI_INK);
        lv_obj_t *pause=cd_button(body,s->state==CD_PAUSED?"Riprendi":"Pausa",580,130,118,48,false,
            s->state==CD_PAUSED?CD_RESUME:CD_PAUSE);
        if(!playing) lv_obj_add_state(pause,LV_STATE_DISABLED);
        btn(body,"Stop",706,130,118,48,false,STOP);
        lv_obj_t *eject=cd_button(body,"Espelli",832,130,128,48,false,CD_EJECT);
        if(s->state==CD_IDLE || s->state==CD_ABSENT || s->state==CD_READING || s->state==CD_EJECTING)
            lv_obj_add_state(eject,LV_STATE_DISABLED);
        lv_obj_t *previous_track=cd_button(body,"|‹",580,190,88,48,false,CD_PREVIOUS);
        lv_obj_t *seek_back=cd_button(body,"‹‹ 10s",676,190,88,48,false,CD_SEEK_BACK);
        lv_obj_t *seek_forward=cd_button(body,"10s ››",772,190,88,48,false,CD_SEEK_FORWARD);
        lv_obj_t *next_track=cd_button(body,"›|",868,190,92,48,false,CD_NEXT);
        if(!playing) {
            lv_obj_add_state(previous_track,LV_STATE_DISABLED);
            lv_obj_add_state(seek_back,LV_STATE_DISABLED);
            lv_obj_add_state(seek_forward,LV_STATE_DISABLED);
            lv_obj_add_state(next_track,LV_STATE_DISABLED);
        }
        cd_button(body,s->repeat?"Ripeti 1 ON":"Ripeti 1",580,250,180,48,s->repeat,CD_REPEAT);
        cd_button(body,s->shuffle?"Casuale ON":"Casuale",772,250,188,48,s->shuffle,CD_SHUFFLE);
        ui_text(body,"Ripeti 1 = traccia corrente",580,316,380,&radio_font_18,UI_MUTED);
        return;
    }
    if(radio) {
        personal_favorite_controls(v,body);
        if(source==RADIO_DAB && v->fm_real) {
            v->dab_revision=app_runtime_dab_status(v->application).revision;
            app_scan_snapshot_t scan=app_runtime_scan_snapshot(v->application);
            bool busy=scan.running || app_runtime_scan_rescan_pending(v->application);
            if(v->dab_scan_confirm) {
                ui_text(body,"La scansione ricostruisce il database DAB del tuner.\nL'elenco salvato resta conservato se interrompi.\nNessun ClearDB. Avviare la ricerca?",24,100,920,&radio_font_21,UI_INK);
                btn(body,"Avvia scansione DAB",24,250,450,56,false,DAB_SCAN_CONFIRM);
                btn(body,"Indietro",500,250,450,56,false,DAB_SCAN_BACK);
                return;
            }
            btn(body,busy?"Interrompi ricerca":"Rileggi servizi DAB",0,290,470,52,false,busy?STOP:DAB_REFRESH);
            btn(body,"Scansione DAB...",490,290,470,52,false,DAB_SCAN);
            ui_text(body,busy?"Tuner occupato: attendi o interrompi":
                scan.failed && app_runtime_dab_status(v->application).scan_mode?"Ricerca DAB non completata: elenco precedente conservato":
                app_runtime_dab_status(v->application).cache_error?"Cache DAB in errore: verifica il salvataggio":
                app_runtime_dab_status(v->application).verified?"Servizi letti; identita ricontrollata prima dell'ascolto":
                "Elenco non verificato: rileggi i servizi prima dell'ascolto",
                0,344,976,&radio_font_18,UI_MUTED);
        }
        if(source==RADIO_DAB && !v->catalog->sources[RADIO_DAB].count) {
            ui_text(body,"Nessun servizio DAB disponibile",100,145,780,&radio_font_28,UI_INK);
            return;
        }
        int playing=p->status==PLAYER_PLAYING && p->source==source?(int)p->item:-1;
        if(v->fm_real && source==RADIO_FM && p->source==RADIO_FM && p->status==PLAYER_PLAYING) {
            playing=-1;
            for(unsigned i=0;i<v->catalog->sources[RADIO_FM].count;++i)
                if(v->catalog->sources[RADIO_FM].items[i].frequency_khz==p->fm_frequency)
                    { playing=(int)i; break; }
        }
        const char *rds_name=source==RADIO_FM && playing>=0 && v->fm_rds &&
            v->fm_rds->valid && v->fm_rds->frequency==p->fm_frequency?v->fm_rds->name:NULL;
        const char *unknown=source==RADIO_FM?"SNR n/d":source==RADIO_DAB?"Qualita n/d":NULL;
        char quality[80];
        snprintf(quality,sizeof(quality),"%s",unknown?unknown:"");
        const radio_reception_t *rx=v->reception;
        if(playing>=0 && rx && ((source==RADIO_FM && !rx->dab && rx->identity==p->fm_frequency) ||
            (source==RADIO_DAB && rx->dab && rx->identity==p->item))) {
            if(source==RADIO_FM && rx->strength_valid)
                snprintf(quality,sizeof(quality),"Segnale %u raw | SNR n/d",rx->strength);
            if(source==RADIO_DAB && rx->quality_valid)
                snprintf(quality,sizeof(quality),"Qualita %u raw",rx->quality);
        }
        carousel_create(&v->carousel,body,&v->catalog->sources[source],v->focus[source],
                        playing,rds_name,quality,unknown,carousel_action,v);
        if(rds_name) {
            lv_obj_t *card=lv_obj_get_child(v->carousel.track,playing);
            if(card) station_image(v,card,NULL,v->fm_rds,235,65,60);
        }
        if(source==RADIO_FM) {
            app_scan_snapshot_t scan=app_runtime_scan_snapshot(v->application);
            v->fm_slider_label=ui_text(body,"",8,278,960,&radio_font_21,UI_INK);
            lv_label_set_text_fmt(v->fm_slider_label,"%u,%02u MHz",v->fm_draft/1000,(v->fm_draft%1000)/10);
            lv_obj_t *slider=radio_slider(body,324,(FM_MAX_KHZ-FM_MIN_KHZ)/FM_STEP_KHZ,
                (int32_t)((v->fm_draft-FM_MIN_KHZ)/FM_STEP_KHZ),fm_slider_event,v);
            v->fm_slider=slider;
            lv_obj_add_event_cb(slider,fm_slider_event,LV_EVENT_RELEASED,v);
            bool busy=p->status==PLAYER_STARTING || p->status==PLAYER_STOPPING || p->status==PLAYER_FAULT;
            if(busy) lv_obj_add_state(slider,LV_STATE_DISABLED);
            if(v->fm_rds && v->fm_rds->valid && p->status==PLAYER_PLAYING &&
               p->source==RADIO_FM && v->fm_rds->frequency==p->fm_frequency && v->fm_rds->text[0]) {
                lv_obj_t *text=ui_text(body,v->fm_rds->text,400,278,576,&radio_font_18,UI_MUTED);
                lv_label_set_long_mode(text,LV_LABEL_LONG_SCROLL_CIRCULAR);
                lv_obj_set_height(text,26);
            }
            else if(v->fm_real && scan.running)
                ui_text(body,"Catalogo FM in aggiornamento",400,278,576,&radio_font_18,UI_MUTED);
            else if(v->fm_real)
                ui_text(body,scan.failed?"Errore scansione: riprova da Info":
                    scan.cache_loaded?"Elenco salvato; ricezione da verificare":
                    scan.complete?(v->catalog->sources[RADIO_FM].count?
                        "Scansione completata":"Scansione completa: nessuna stazione trovata"):
                    "Scansione non completata / in attesa",400,278,576,&radio_font_18,UI_MUTED);
        } else if(source!=RADIO_DAB || !v->fm_real) ui_text(body,source==RADIO_DAB && v->dab_legacy_unverified?
            "Elenco DAB non verificato: ascolto sospeso fino alla verifica dei servizi.":
            "Scorri per esplorare. Tocca una stazione per ascoltare.",0,292,976,&radio_font_18,UI_MUTED);
        return;
    }
    /* Music remains the U04 fixture until its dedicated milestone. */
    unsigned count=v->catalog->sources[source].count;
    for(unsigned i=0;i<count && i<3;++i) {
        char text[160];
        bool listening=p->status==PLAYER_PLAYING && p->source==source && p->item==i;
        const char *detail=radio_catalog_item(v->catalog,source,i)->detail;
        snprintf(text,sizeof(text),"%s\n%s\n%s",item_name(v,source,i),detail,listening?"■ In ascolto":"Tocca per ascoltare");
        btn(body,text,0,68+(int)i*92,600,84,v->focus[source]==i,PLAY_BASE+i);
    }
    ui_text(body,"Ascolto",636,82,320,&radio_font_28,UI_INK);
    ui_text(body,p->status==PLAYER_PLAYING && p->source==source?item_name(v,source,p->item):"Seleziona una traccia",636,132,320,&radio_font_21,UI_INK);
    ui_text(body,"Nessun audio reale",636,220,320,&radio_font_18,UI_MUTED);
}
static lv_obj_t *state_button(lv_obj_t *parent,const char *text,int x,int y,int w,int h,bool selected,intptr_t action)
{
    lv_obj_t *button=ui_button(parent,text,x,y,w,h,selected,on_action,action);
    lv_obj_set_style_opa(button,LV_OPA_40,LV_STATE_DISABLED);
    return button;
}
static void cellular_button(radio_view_t *v,lv_obj_t *body,const char *text,int x,int y,int w,
    intptr_t action,cellular_action_t request)
{
    lv_obj_t *button=ui_button(body,text,x,y,w,52,false,on_action,action);
    lv_obj_set_style_opa(button,LV_OPA_40,LV_STATE_DISABLED);
    if(!cellular_action_available(v->cellular_available?&v->cellular:NULL,request)) lv_obj_add_state(button,LV_STATE_DISABLED);
}
static void update_settings(radio_view_t *v,lv_obj_t *body)
{
    const update_status_t *u=&v->update;
    ui_text(body,"Aggiornamenti",0,8,976,&radio_font_28,UI_INK);
    ui_text(body,"Versione attuale",0,62,320,&radio_font_21,UI_MUTED);
    ui_text(body,v->app_version?v->app_version:"Simulatore",360,62,616,&radio_font_21,UI_INK);
    ui_text(body,"Versione precedente",0,110,320,&radio_font_21,UI_MUTED);
    ui_text(body,u->previous[0]?u->previous:"Non disponibile",360,110,616,&radio_font_21,UI_INK);
    ui_text(body,"Aggiornamento disponibile",0,158,350,&radio_font_21,UI_MUTED);
    ui_text(body,u->available[0]?u->available:u->checked?"Nessuno":"Da verificare",
        360,158,616,&radio_font_21,UI_INK);

    const char *status=u->busy?u->notice:!u->configured?"Servizio aggiornamenti non configurato":
        !u->online?"Offline":u->checking?"Verifica in corso":
        u->check_failed?"Verifica non riuscita":u->notice[0]?u->notice:
        u->checked && !u->available[0]?"Nessun aggiornamento disponibile":"";
    ui_text(body,status,0,211,976,&radio_font_18,UI_MUTED);
    bool idle=!u->busy && !u->checking;
    lv_obj_t *check=state_button(body,"Verifica aggiornamenti",0,269,350,52,false,RELEASE_CHECK);
    if(!u->configured || !u->online || !idle) lv_obj_add_state(check,LV_STATE_DISABLED);
    if(u->available[0]) {
        lv_obj_t *apply=state_button(body,u->staged?"Installa":"Scarica",370,269,260,52,
            false,u->staged?RELEASE_INSTALL:RELEASE_DOWNLOAD);
        if(!idle || u->check_failed || (!u->online && !u->staged))
            lv_obj_add_state(apply,LV_STATE_DISABLED);
    }
    if(u->support_available && app_runtime_feature_available(v->application,APP_FEATURE_SUPPORT)) {
        btn(body,u->support_enabled?"Disattiva assistenza":"Consenti assistenza per 30 min",
            0,326,400,44,false,SUPPORT_TOGGLE);
        char assistance[112];
        snprintf(assistance,sizeof(assistance),"%s · ID %s",
            u->support_enabled?(u->support_sent?"Report tecnico inviato":"In attesa di richieste"):
            "Invio di eventi tecnici su richiesta",u->support_id);
        ui_text(body,assistance,420,336,550,&radio_font_18,UI_MUTED);
    }
}
static void settings(radio_view_t *v, lv_obj_t *body)
{
    if(v->page==PAGE_DETAIL && v->detail==EQUALIZER_DETAIL) {
        equalizer_settings(v,body);
        return;
    }
    if(v->page==PAGE_DETAIL && v->detail==UPDATES_DETAIL) {
        update_settings(v,body);
        return;
    }
    if(v->page==PAGE_DETAIL && v->detail==8) {
        const cellular_state_t *c=v->cellular_available?&v->cellular:NULL;
        ui_text(body,"Dati mobili",0,8,976,&radio_font_28,UI_INK);
        ui_text(body,v->cellular_notice[0]?v->cellular_notice:c?c->message:"Modem non disponibile nel simulatore",0,60,976,&radio_font_21,UI_INK);
        if(!c) return;
        if(v->cellular_requested) { ui_text(body,"Arresto ascolto prima del cambio rete",0,190,976,&radio_font_21,UI_INK); return; }
        ui_text(body,c->operator_name,0,102,976,&radio_font_18,UI_MUTED);
        ui_text(body,c->apn_set?"APN impostato per questa sessione":"APN da impostare",0,138,976,&radio_font_18,UI_INK);
        if(c->busy) { btn(body,"Annulla e spegni",0,190,400,52,false,CELL_ABORT); return; }
        cellular_button(v,body,"Attiva modem",0,190,300,CELL_ON,CELL_ENABLE);
        cellular_button(v,body,"Imposta APN",320,190,300,CELL_APN_EDIT,CELL_SET_APN);
        if(c->phase==CELL_PIN) btn(body,"Inserisci PIN",640,190,300,52,false,CELL_PIN_EDIT);
        cellular_button(v,body,"Connetti dati",0,258,300,CELL_DATA,CELL_CONNECT);
        cellular_button(v,body,"Spegni modem",320,258,300,CELL_OFF_ACTION,CELL_DISABLE);
        cellular_button(v,body,"Usa Wi-Fi",640,258,300,CELL_WIFI_ACTION,CELL_USE_WIFI);
        ui_text(body,"Roaming disabilitato. La connessione usa il traffico della SIM.",0,318,976,&radio_font_18,UI_MUTED);
        ui_text(body,"Cambio rete: ascolto fermato. Alla riaccensione il modem resta spento.",0,344,976,&radio_font_18,UI_MUTED);
        return;
    }

    if(v->page==PAGE_DETAIL && v->detail==4 && v->bluetooth_available) {
        const bt_state_t *s=&v->bluetooth;
        ui_text(body,"Bluetooth",0,0,320,&radio_font_28,UI_INK);
        lv_obj_t *search=state_button(body,s->busy?"Annulla":"Cerca dispositivi",680,0,296,48,false,s->busy?BT_ABORT:BT_SEARCH);
        if(s->cleanup_failed || (!s->available && !s->busy) || (s->busy && (s->phase==BT_FORGETTING || s->phase==BT_DISCONNECTING))) lv_obj_add_state(search,LV_STATE_DISABLED);
        ui_text(body,s->message,0,50,976,&radio_font_18,UI_INK);
        int selected=bt_find(s,v->bluetooth_selected);
        if(v->bluetooth_forget_confirm) {
            char question[180]; snprintf(question,sizeof(question),"Dimenticare %s? L'associazione verra rimossa.",selected>=0?s->devices[selected].name:"il dispositivo selezionato");
            ui_text(body,question,0,124,976,&radio_font_21,UI_INK);
            lv_obj_t *yes=state_button(body,"Dimentica",0,204,300,52,false,BT_REMOVE_YES);
            if(selected<0 || s->busy || !s->available) lv_obj_add_state(yes,LV_STATE_DISABLED);
            btn(body,"Annulla",324,204,300,52,false,BT_REMOVE_NO);
            return;
        }
        lv_obj_t *list=ui_panel(body,0,92,976,158,UI_PAPER); v->bluetooth_list=list;
        lv_obj_add_flag(list,LV_OBJ_FLAG_SCROLLABLE); lv_obj_set_scroll_dir(list,LV_DIR_VER);
        lv_obj_set_scrollbar_mode(list,LV_SCROLLBAR_MODE_ON);
        for(unsigned i=0;i<s->count;i++) {
            const bt_device_t *d=&s->devices[i]; char row[240];
            snprintf(v->bluetooth_rows[i],sizeof(v->bluetooth_rows[i]),"%s",d->path);
            const char *status=d->connected?(d->pcm?"Connesso A2DP":"Link connesso"):d->paired?"Associato":"Da associare";
            snprintf(row,sizeof(row),"%s  %s\n%s%s",d->name,status,d->address,
                d->resolved?(d->sink?"  Audio Sink":"  Non compatibile"):"  Servizi da verificare");
            lv_obj_t *button=state_button(list,row,0,(int)i*64,952,60,(int)i==selected,BT_ROW_BASE+i);
            lv_obj_t *label=lv_obj_get_child(button,0);
            lv_obj_set_height(label,56); lv_label_set_long_mode(label,LV_LABEL_LONG_DOT); lv_obj_center(label);
            if(s->busy) lv_obj_add_state(button,LV_STATE_DISABLED);
        }
        const bt_device_t *d=selected>=0?&s->devices[selected]:NULL;
        const char *names[]={"Associa","Connetti","Disconnetti","Dimentica"};
        intptr_t actions[]={BT_ASSOCIATE,BT_LINK,BT_UNLINK,BT_REMOVE};
        bool enabled[]={d && !d->paired,d && d->paired && !d->pcm,d && d->connected,d!=NULL};
        for(unsigned i=0;i<4;i++) {
            lv_obj_t *button=state_button(body,names[i],(int)i*246,262,238,48,false,actions[i]);
            if(!enabled[i] || s->busy || !s->available || s->cleanup_failed) lv_obj_add_state(button,LV_STATE_DISABLED);
        }
        ui_text(body,v->bluetooth_selected[0] && !d?"Dispositivo assente. Cerca nuovamente.":
            "Solo cuffie / Audio Sink. Uscita e riproduzione non cambiano.",0,326,976,&radio_font_18,UI_MUTED);
        return;
    }
    if(v->page==PAGE_DETAIL && v->detail==3 && v->wifi_available) {
        const wifi_state_t *w=&v->wifi;
        if(v->wifi_edit) {
            wifi_network_t *n=&v->wifi_selected; char label[180];
            ui_text(body,"Configura rete",0,0,450,&radio_font_28,UI_INK);
            btn(body,"Indietro",752,0,224,44,false,WIFI_EDIT_BACK);
            snprintf(label,sizeof(label),"Rete: %s",n->ssid[0]?n->ssid:"inserisci SSID");
            btn(body,label,0,55,476,48,false,WIFI_EDIT_SSID);
            snprintf(label,sizeof(label),"Sicurezza: %s",wifi_security_name(n->security));
            btn(body,label,492,55,484,48,false,WIFI_SECURITY);
            if(wifi_is_enterprise(n)) {
                static const char *const methods[]={"PEAP / MSCHAPv2","TTLS / PAP","TTLS / MSCHAPv2","TLS / certificato"};
                btn(body,methods[n->eap],0,110,476,48,false,WIFI_EAP_METHOD);
                snprintf(label,sizeof(label),"Identita: %s",n->identity); btn(body,label,492,110,484,48,false,WIFI_IDENTITY);
                snprintf(label,sizeof(label),"Anonima: %s",n->anonymous[0]?n->anonymous:"nessuna"); btn(body,label,0,165,476,48,false,WIFI_ANONYMOUS);
                snprintf(label,sizeof(label),"Server: %s",n->domain); btn(body,label,492,165,484,48,false,WIFI_DOMAIN);
                snprintf(label,sizeof(label),"Certificati: %s",n->certificate); btn(body,label,0,220,476,48,false,WIFI_CERTIFICATE);
                ui_text(body,"CA e dominio obbligatori. Verifica Data e ora.",492,224,484,&radio_font_18,UI_MUTED);
            } else if(n->security==WIFI_WEP) {
                btn(body,n->wep_shared?"Autenticazione: Shared Key":"Autenticazione: Open System",0,110,476,48,false,WIFI_WEP_AUTH);
                snprintf(label,sizeof(label),"Indice chiave: %u",n->wep_index+1); btn(body,label,492,110,484,48,false,WIFI_WEP_INDEX);
                ui_text(body,"WEP e obsoleto. Usare solo per compatibilita.",0,180,976,&radio_font_18,UI_MUTED);
            } else if(n->security==WIFI_WPA2 && v->wifi_manual) {
                btn(body,n->tkip?"AES + TKIP (legacy)":"AES / CCMP",0,110,476,48,false,WIFI_CIPHER);
            }
            ui_text(body,v->wifi_notice,0,278,976,&radio_font_18,UI_INK);
            btn(body,"Connetti",0,316,300,48,false,WIFI_SUBMIT);
            return;
        }
        ui_text(body,"Wi-Fi",0,0,200,&radio_font_28,UI_INK);
        char info[256]; snprintf(info,sizeof(info),"%s%s%s%s%s",w->connected_ssid,
            w->connected_ssid[0]?": ":"",w->message,w->address[0]?"  IP ":"",w->address);
        ui_text(body,info,0,48,976,&radio_font_18,UI_INK);
        btn(body,"Rete nascosta",220,0,280,44,false,WIFI_ADD);
        if(v->wifi_forget_confirm) {
            ui_text(body,"Disconnettere e dimenticare la rete?",0,120,950,&radio_font_21,UI_INK);
            btn(body,"Dimentica",0,190,300,56,false,WIFI_CONFIRM);
            btn(body,"Annulla",324,190,300,56,false,WIFI_CANCEL);
            return;
        }
        lv_obj_t *search=ui_button(body,"Cerca reti",520,0,216,44,false,on_action,WIFI_SEARCH);
        if(w->busy || w->fault) lv_obj_add_state(search,LV_STATE_DISABLED);
        btn(body,w->busy?"Annulla":"Dimentica",752,0,224,44,false,WIFI_REMOVE);
        lv_obj_t *list=ui_panel(body,0,98,976,168,UI_PAPER);
        v->wifi_list=list;
        lv_obj_add_flag(list,LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scroll_dir(list,LV_DIR_VER);
        lv_obj_set_scrollbar_mode(list,LV_SCROLLBAR_MODE_ON);
        for(unsigned i=0;i<w->count;++i) {
            char row[140]; snprintf(row,sizeof(row),"%s%s%s   %d dBm   %s",w->networks[i].ssid,
                w->networks[i].hex[0]?"":"  ",w->networks[i].hex[0]?"":w->networks[i].bssid,
                w->networks[i].signal,wifi_security_name(w->networks[i].security));
            lv_obj_t *b=ui_button(list,row,0,(int)i*58,952,52,false,on_action,WIFI_NET_BASE+i);
            if(w->busy || w->connected || w->fault || !w->networks[i].supported) lv_obj_add_state(b,LV_STATE_DISABLED);
        }
        if(w->connected) {
            const char *internet=w->internet==WIFI_INTERNET_AVAILABLE?"Internet disponibile":
                w->internet==WIFI_INTERNET_PORTAL?"Accesso richiesto":
                w->internet==WIFI_INTERNET_UNKNOWN?"Internet da verificare":"Verifica in corso";
            ui_text(body,internet,0,284,430,&radio_font_21,UI_INK);
            if(w->negotiated[0]) ui_text(body,w->negotiated,0,322,430,&radio_font_18,UI_MUTED);
            if(!w->busy && (w->internet==WIFI_INTERNET_PORTAL || w->internet==WIFI_INTERNET_UNKNOWN))
                btn(body,"Accedi alla rete",446,285,250,48,false,WIFI_PORTAL);
            if(!w->busy && w->internet!=WIFI_INTERNET_CHECKING && w->internet!=WIFI_INTERNET_IDLE)
                btn(body,"Verifica Internet",720,285,256,48,false,WIFI_INTERNET_RECHECK);
        } else if(v->wifi_notice[0])
            ui_text(body,v->wifi_notice,0,286,976,&radio_font_18,UI_MUTED);
        return;
    }
    if(v->page==PAGE_SETTINGS) {
        v->settings_list=ui_panel(body,0,0,976,368,UI_PAPER);
        lv_obj_add_flag(v->settings_list,LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scroll_dir(v->settings_list,LV_DIR_VER);
        for(unsigned i=0;i<6;++i) {
            char row[140];
            snprintf(row,sizeof(row),"%s  ·  %s   ›",sections[i],i==3 && v->wifi_available?
                     (v->wifi.connected?"Connesso":v->wifi.busy?"Operazione in corso":"Non connesso"):
                     i==4?bt_connection_status(v->bluetooth_available?&v->bluetooth:NULL):values[i]);
            btn(v->settings_list,row,0,(int)i*60,960,52,v->settings_focus==i,DETAIL_BASE+i);
        }
        btn(v->settings_list,"Aggiornamenti",0,360,960,52,v->settings_focus==6,OPEN_UPDATES);
        btn(v->settings_list,"Camera - Scatta e galleria",0,420,960,52,v->settings_focus==7,DETAIL_BASE+6);
        btn(v->settings_list,"Microfono - Registra e ascolta",0,480,960,52,v->settings_focus==8,DETAIL_BASE+7);
        const char *lte_status=!v->cellular_available?"Non disponibile":
            v->cellular.busy?"Operazione in corso":v->cellular.phase==CELL_ONLINE?"Connesso":"Non connesso";
        char lte_row[80];
        snprintf(lte_row,sizeof(lte_row),"Dati mobili  ·  %s   ›",lte_status);
        btn(v->settings_list,lte_row,0,540,960,52,v->settings_focus==9,CELL_PAGE);
        bool youtube=app_runtime_youtube_available(v->application);
        if(youtube) btn(v->settings_list,"Cerca su YouTube",0,600,960,52,v->settings_focus==10,OPEN_YOUTUBE);
        btn(v->settings_list,"Browser - Internet e ricerca",0,youtube?660:600,960,52,
            v->settings_focus==(youtube?11u:10u),DETAIL_BASE+9);
        btn(v->settings_list,"Equalizzatore",0,youtube?720:660,960,52,
            v->settings_focus==(youtube?12u:11u),OPEN_EQUALIZER);
        if(v->settings_focus>=6) lv_obj_scroll_to_y(v->settings_list,(v->settings_focus-5)*60,LV_ANIM_OFF);
    } else {
        ui_text(body,sections[v->detail],0,8,976,&radio_font_28,UI_INK);
        if(v->detail==2) { audio_settings(v,body); return; }
        if(v->detail==0) {
            char setting[80];
            unsigned level=v->brightness? v->brightness/10-7:0;
            snprintf(setting,sizeof(setting),"Luminosita: livello %u/4",level+1);
            v->display_slider_label=ui_text(body,setting,0,66,976,&radio_font_21,UI_INK);
            (void)radio_slider(body,132,3,(int32_t)level,display_slider_event,v);
            char timeout[90];
            snprintf(timeout,sizeof(timeout),"Timeout %u s (tocca per cambiare)",v->timeout_seconds);
            btn(body,timeout,0,184,976,52,false,DISPLAY_TIMEOUT_NEXT);
            ui_text(body,"Quattro livelli visibili. Al minimo la luce resta accesa; timeout senza stop audio.",
                0,254,976,&radio_font_18,UI_MUTED);
            const char *save=v->save_state==UI_SAVE_UNCHANGED?"Nessuna modifica da salvare":
                v->save_state==UI_SAVE_DIRTY?"Modifiche in attesa di salvataggio":
                v->save_state==UI_SAVE_RUNNING?"Salvataggio in corso":
                v->save_state==UI_SAVE_CONFIRMED?"Modifiche salvate":
                "Salvataggio non confermato. Conserva i valori attuali.";
            ui_text(body,save,
                0,294,976,&radio_font_18,UI_MUTED);
            return;
        }
        if(v->detail==1 && app_runtime_time_available(v->application)) {
            char line[200];
            snprintf(line,sizeof(line),"%s: %s\nLinux: %s",v->timezone?"UTC":"Italia",v->time_status.local,v->time_status.os);
            ui_text(body,line,0,50,976,&radio_font_18,UI_INK);
            snprintf(line,sizeof(line),"RTC (UTC): %s",v->time_status.rtc);
            ui_text(body,line,0,116,976,&radio_font_18,UI_INK);
            snprintf(line,sizeof(line),"Origine: %s",v->time_status.source);
            ui_text(body,line,0,154,976,&radio_font_18,UI_INK);
            ui_text(body,v->time_status.validity,0,190,976,&radio_font_18,UI_INK);
            btn(body,v->timezone?"Imposta ora UTC":"Imposta ora italiana",0,224,470,52,false,TIME_EDIT);
            btn(body,"Rileggi",490,224,230,52,false,TIME_REFRESH);
            btn(body,"Confermo ora verificata",0,282,470,52,false,TIME_ATTEST);
            btn(body,"Aggiorna ora da Internet",490,282,470,52,false,TIME_NETWORK);
            ui_text(body,v->time_busy?"Operazione ora in corso":v->time_status.error[0]?v->time_status.error:
                v->time_failed?"Operazione ora non riuscita":
                "Conferma solo dopo confronto con una fonte esterna affidabile.",0,342,976,&radio_font_18,UI_MUTED);
            btn(body,v->timezone?"Fuso orario: UTC":"Fuso orario: Italia",0,394,470,52,false,TIME_ZONE_NEXT);
            return;
        }
        if(v->detail==5 && app_runtime_time_available(v->application)) {
            char line[240];
            snprintf(line,sizeof(line),"Ora: %s | %s",v->time_status.source,v->time_status.validity);
            ui_text(body,line,0,50,976,&radio_font_18,UI_INK);
            snprintf(line,sizeof(line),"Player: %s / %s / %s",player_status_text(v->player.status,v->player.error),
                radio_source_name(v->player.source),diagnostic_player_error(v->player.error));
            ui_text(body,line,0,88,976,&radio_font_18,UI_INK);
            snprintf(line,sizeof(line),"Wi-Fi: %s",v->wifi_available?v->wifi.message:"non disponibile");
            ui_text(body,line,0,126,976,&radio_font_18,UI_INK);
            snprintf(line,sizeof(line),"Bluetooth: %s",bt_connection_status(v->bluetooth_available?&v->bluetooth:NULL));
            ui_text(body,line,0,164,976,&radio_font_18,UI_INK);
            btn(body,"Rileggi stati",0,220,300,52,false,TIME_REFRESH);
            if(v->fm_real) {
                app_scan_snapshot_t scan=app_runtime_scan_snapshot(v->application);
                btn(body,scan.running?"Interrompi scansione FM":"Aggiorna stazioni FM",
                    320,220,500,52,false,scan.running?STOP:FM_RESCAN);
                ui_text(body,scan.running?"Scansione silenziosa in corso":
                    scan.cache_error?"Cache non salvata/valida: dati precedenti conservati":
                    scan.failed?"Scansione interrotta da un errore":
                    scan.cache_loaded?"Elenco salvato. Aggiorna per verificare la ricezione":
                    scan.complete?"Catalogo FM aggiornato":"Scansione FM in attesa",
                    0,288,976,&radio_font_18,UI_MUTED);
            } else {
                btn(body,"Aggiorna ora da Internet",320,220,390,52,false,TIME_NETWORK);
                ui_text(body,v->time_busy?"Operazione ora in corso":v->time_status.error[0]?v->time_status.error:
                    v->time_failed?"Operazione ora non riuscita":
                    "NTP: richiede rete, due server concordi, poi scrive Linux e RTC.",
                    0,288,976,&radio_font_18,UI_MUTED);
            }
            system_snapshot_t system=app_runtime_system_status(v->application);
            ui_text(body,system.poweroff.qualified?"Spegnimento elettrico verificato":
                "Arresto sicuro disponibile; spegnimento elettrico non verificato",
                0,320,976,&radio_font_18,UI_MUTED);
            ui_text(body,system.telemetry.qualified?"Misure batteria verificate":
                "Batteria non calibrata; autonomia non disponibile",
                0,344,976,&radio_font_18,UI_MUTED);
            return;
        }
        ui_text(body,values[v->detail],0,66,976,&radio_font_21,UI_INK);
        ui_text(body,v->detail==5?"Radio4G 0.4.0 · LVGL 9.3.0\nBackend simulato · nessun accesso alle periferiche":
                "Valori dimostrativi",0,130,976,&radio_font_18,UI_MUTED);
        if(v->detail==3) {
            btn(body,"Prova inserimento password",0,194,500,56,false,EDIT_PASSWORD);
            ui_text(body,v->password_tested?"Inserimento riuscito. Password scartata.":
                "Prova tastiera: nessuna connessione o salvataggio.",0,272,976,&radio_font_18,UI_MUTED);
        }
        if(v->detail==5 && v->fm_real) {
            app_scan_snapshot_t scan=app_runtime_scan_snapshot(v->application);
            btn(body,scan.running?"Interrompi scansione FM":"Aggiorna stazioni FM",
                0,194,500,56,false,scan.running?STOP:FM_RESCAN);
            ui_text(body,scan.running?"Scansione silenziosa in corso":
                scan.cache_error?"Cache non salvata/valida: dati precedenti conservati":
                scan.failed?"Scansione interrotta da un errore":
                scan.cache_loaded?"Elenco salvato. Aggiorna per verificare la ricezione":
                scan.complete?"Catalogo FM aggiornato":"Scansione FM in attesa",
                0,272,976,&radio_font_18,UI_MUTED);
        }
    }
}
void radio_view_init(radio_view_t *v, app_runtime_t *application,
                     const radio_catalog_t *catalog)
{
    memset(v,0,sizeof(*v));
    browser_view_init(&v->browser,application);
    v->browser_resources_safe=true;
    v->browser_return=PAGE_SETTINGS;
    v->application=application;
    v->player=app_runtime_player_snapshot(application);
    v->controls=app_runtime_controls_snapshot(application);
    v->catalog=catalog;
    v->radio_tab=RADIO_FM;
    v->fm_draft=98700;
    v->brightness=80; v->timeout_seconds=60;
    v->music_tab=RADIO_CD;
    v->microphone_status.safe=true;
    v->screen=lv_screen_active();
    lv_obj_set_user_data(v->screen,v);
    v->dirty=true;
    radio_view_refresh(v);
}
void radio_view_input(void *context, input_action_t action, int value, uint32_t now)
{
    radio_view_t *v=context;
    app_runtime_control(v->application,action,value,now);
    v->controls=app_runtime_controls_snapshot(v->application);
    if(v->controls.power!=CONTROL_AWAKE) ui_form_close(&v->form);
    if(v->form.root) return;
    if(action!=INPUT_NAVIGATE || v->controls.power!=CONTROL_AWAKE) return;
    if(v->page==PAGE_MUSIC && v->music_tab==RADIO_CD && v->cd_list) {
        lv_obj_scroll_by(v->cd_list,0,-value*54,LV_ANIM_ON);
        return;
    }
    if(v->page==PAGE_RADIO && v->favorite_list) {
        lv_obj_scroll_by(v->favorite_list,0,-value*52,LV_ANIM_ON);
        return;
    }
    if(v->page==PAGE_RADIO && v->radio_tab==RADIO_WEB && v->web) {
        if(v->web_list) lv_obj_scroll_by(v->web_list,0,-value*60,LV_ANIM_ON);
        return;
    }
    if(v->page==PAGE_MUSIC && v->music_tab==RADIO_SD && v->sd_list) {
        lv_obj_scroll_by(v->sd_list,0,-value*64,LV_ANIM_ON); return;
    }
    unsigned *focus=NULL,count=0;
    if(v->page==PAGE_RADIO || v->page==PAGE_MUSIC) {
        radio_source_t source=explored(v);
        focus=&v->focus[source];
        count=v->catalog->sources[source].count;
        if(v->page==PAGE_MUSIC && source!=RADIO_CD && count>3) count=3;
    } else if(v->page==PAGE_SETTINGS) { focus=&v->settings_focus; count=app_runtime_youtube_available(v->application)?13:12; }
    if(!focus || !count) return;
    int64_t next=(int64_t)*focus+value;
    *focus=(unsigned)(next<0?0:next>=count?count-1:next);
    if(v->page==PAGE_SETTINGS && v->settings_list)
        lv_obj_scroll_to_y(v->settings_list,v->settings_focus>=6?(v->settings_focus-5)*60:0,LV_ANIM_OFF);
    if(v->page==PAGE_RADIO && v->carousel.track)
        carousel_focus(&v->carousel,*focus);
    else v->dirty=true;
}
static void overlays(radio_view_t *v)
{
    const controls_t *c=&v->controls;
    if(c->power!=CONTROL_AWAKE) {
        lv_obj_t *cover=ui_panel(v->screen,0,0,1024,600,UI_PAPER);
        lv_obj_add_flag(cover,LV_OBJ_FLAG_CLICKABLE);
        if(c->power==CONTROL_STANDBY) lv_obj_add_event_cb(cover,on_action,LV_EVENT_CLICKED,(void *)(intptr_t)WAKE);
        ui_text(cover,c->power==CONTROL_STANDBY?"Standby":"Arresto in corso",
                240,220,640,&radio_font_28,UI_INK);
        ui_text(cover,c->power==CONTROL_STANDBY?"Audio fermo. Tocca per tornare senza avviare l'ascolto.":
                "Attendi. Al termine, togli alimentazione se la radio resta accesa.",
                160,290,740,&radio_font_21,UI_MUTED);
    } else if(c->volume_visible) {
        lv_obj_t *box=ui_panel(v->screen,320,364,384,84,UI_SURFACE);
        lv_obj_remove_flag(box,LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_border_width(box,1,0);
        lv_obj_set_style_border_color(box,lv_color_hex(UI_LINE),0);
        lv_obj_set_style_radius(box,10,0);
        char value[48];
        snprintf(value,sizeof(value),"%u%% %s",c->volume,c->muted?"· Muto":"");
        ui_text(box,v->output_state==AUDIO_OUTPUT_BT_ACTIVE?"Volume Bluetooth":
                v->microphone_status.state==MIC_PLAYING?"Volume registrazione":v->fm_real?"Volume radio":"Volume simulato",
                20,10,344,&radio_font_18,UI_MUTED);
        ui_text(box,value,20,36,344,&radio_font_28,UI_INK);
    }
}
app_browser_environment_t radio_view_browser_environment(const radio_view_t *v)
{
    bool same_wifi=v->wifi_available && v->wifi.connected &&
        v->wifi_portal_generation==v->wifi.link_generation &&
        (!v->cellular_available || (v->cellular.wifi_selected && !v->cellular.busy));
    return (app_browser_environment_t){v->browser_audio_enabled,v->browser_resources_safe,
        same_wifi,v->browser.youtube_online};
}
void radio_view_publish_navigation(radio_view_t *v)
{
    app_runtime_cd_visible(v->application,v->page==PAGE_MUSIC && v->music_tab==RADIO_CD);
    app_runtime_capture_visibility(v->application,SERVICE_CAMERA,v->page==PAGE_CAMERA);
    app_runtime_capture_visibility(v->application,SERVICE_MICROPHONE,v->page==PAGE_MICROPHONE);
    app_runtime_preferences_navigation(v->application,
        v->page>=PAGE_CAMERA?PAGE_SETTINGS:
            v->page==PAGE_HOME && v->resume_available?v->resume_page:v->page,
        v->radio_tab,v->music_tab,v->focus[RADIO_FM],v->fm_draft);
}
void radio_view_refresh(radio_view_t *v)
{
    v->player=app_runtime_player_snapshot(v->application);
    v->controls=app_runtime_controls_snapshot(v->application);
    radio_preferences_t preferences=app_runtime_preferences_snapshot(v->application);
    if(memcmp(&preferences.eq,&v->eq,sizeof(v->eq)) || preferences.brightness!=v->brightness ||
       preferences.timeout_seconds!=v->timeout_seconds || preferences.timezone!=v->timezone) {
        v->eq=preferences.eq; v->brightness=preferences.brightness;
        v->timeout_seconds=preferences.timeout_seconds; v->timezone=preferences.timezone; v->dirty=true;
    }
    personal_t personal=app_runtime_personal_snapshot(v->application);
    if(memcmp(&personal,&v->personal,sizeof(personal))) { v->personal=personal; v->dirty=true; }
    bool camera_waiting=app_runtime_capture_transition(v->application,SERVICE_CAMERA).operation!=0;
    bool mic_waiting=app_runtime_capture_transition(v->application,SERVICE_MICROPHONE).operation!=0;
    if(camera_waiting!=v->camera_waiting || mic_waiting!=v->microphone_waiting) {
        v->camera_waiting=camera_waiting;
        v->microphone_waiting=mic_waiting;
        v->dirty=true;
    }
    app_capture_status_t camera=app_runtime_capture_status(v->application,SERVICE_CAMERA);
    app_capture_status_t mic=app_runtime_capture_status(v->application,SERVICE_MICROPHONE);
    if(camera.notice[0] && strcmp(camera.notice,v->camera_status.message)) {
        snprintf(v->camera_status.message,sizeof(v->camera_status.message),"%s",camera.notice);
        v->dirty=true;
    }
    if(mic.notice[0] && strcmp(mic.notice,v->microphone_status.message)) {
        snprintf(v->microphone_status.message,sizeof(v->microphone_status.message),"%s",mic.notice);
        v->dirty=true;
    }
    bool cellular_pending=app_runtime_cellular_pending(v->application);
    if(v->cellular_requested!=cellular_pending) {
        v->cellular_requested=cellular_pending;
        v->dirty=true;
    }
    if(v->page==PAGE_BROWSER || v->browser.root || v->browser.observed.active) {
        if(v->page==PAGE_BROWSER && !v->browser.root && !v->browser.close_requested)
            browser_view_open(&v->browser,v->screen);
        bool youtube=v->browser.youtube_mode;
        browser_view_poll(&v->browser,lv_tick_get());
        app_browser_flow_t flow=app_runtime_browser_flow(v->application);
        v->browser_audio_requested=app_runtime_browser_audio_requested(v->application);
        if(v->browser.root) {
            const char *output=v->output_state==AUDIO_OUTPUT_BT_ACTIVE?"Audio: Bluetooth":
                v->output_state==AUDIO_OUTPUT_JACK?"Audio: jack":
                v->output_state==AUDIO_OUTPUT_EXTERNAL?"Audio: esterni":"Audio: speaker";
            lv_obj_t *label=lv_obj_get_child(v->browser.output_button,0);
            if(strcmp(lv_label_get_text(label),output)) lv_label_set_text(label,output);
            if(v->controls.volume_visible && !youtube) {
                char volume[48];
                snprintf(volume,sizeof(volume),"Volume %u%%%s",v->controls.volume,v->controls.muted?" - Muto":"");
                if(strcmp(lv_label_get_text(v->browser.status),volume)) lv_label_set_text(v->browser.status,volume);
            } else if(!youtube && v->browser.rendered==v->browser.observed.revision &&
                      strcmp(lv_label_get_text(v->browser.status),v->browser.observed.status))
                lv_label_set_text(v->browser.status,v->browser.observed.status);
        }
        if(flow.ready_to_close && browser_view_cleanup(&v->browser)) {
            v->browser_audio_requested=false;
            if(v->browser.portal_mode) {
                v->browser.portal_mode=false;
                v->detail=3;
                v->page=PAGE_DETAIL;
            } else v->page=v->browser_return;
            v->browser.youtube_mode=false;
            v->dirty=true;
        } else return;
    }
    if(app_runtime_media_available(v->application,RADIO_SD)) {
        sd_snapshot_t next=app_runtime_sd_snapshot(v->application);
        sd_play_snapshot_t play=app_runtime_sd_play_snapshot(v->application);
        if(next.revision!=v->sd_status.revision || play.revision!=v->sd_play.revision) {
            v->sd_status=next; v->sd_play=play; v->dirty=true;
        }
    }
    if(v->sd_page_pending && v->sd_list) sd_fill(v);
    if(app_runtime_media_available(v->application,RADIO_CD)) {
        cd_snapshot_t next=app_runtime_cd_snapshot(v->application);
        if(next.revision!=v->cd_status.revision) { v->cd_status=next; v->dirty=true; }
    }
    if(v->controls.power==CONTROL_AWAKE && (v->bluetooth_available || v->carousel.track || v->wifi_list || v->web_list || v->cd_list || v->sd_list || v->settings_list || v->camera_scroll || v->favorite_list || v->preset_list ||
        (v->page==PAGE_DETAIL && v->detail==EQUALIZER_DETAIL))) {
        lv_indev_t *input=NULL;
        while((input=lv_indev_get_next(input))) {
            if(lv_indev_get_type(input)==LV_INDEV_TYPE_POINTER &&
               lv_indev_get_state(input)==LV_INDEV_STATE_PRESSED) return;
        }
        if(v->wifi_list && lv_obj_is_scrolling(v->wifi_list)) return;
        if(v->bluetooth_list && lv_obj_is_scrolling(v->bluetooth_list)) return;
        if(v->web_list && lv_obj_is_scrolling(v->web_list)) return;
        if(v->cd_list && lv_obj_is_scrolling(v->cd_list)) return;
        if(v->sd_list && lv_obj_is_scrolling(v->sd_list)) return;
        if(v->settings_list && lv_obj_is_scrolling(v->settings_list)) return;
        if(v->favorite_list && lv_obj_is_scrolling(v->favorite_list)) return;
        if(v->preset_list && lv_obj_is_scrolling(v->preset_list)) return;
        if(v->camera_scroll && lv_obj_is_scrolling(v->camera_scroll)) return;
        if(!v->dirty && v->carousel.track && lv_obj_is_scrolling(v->carousel.track)) return;
    }

    if(!v->dirty && v->rendered_revision==v->player.revision &&
       v->rendered_controls==v->controls.revision) return;
    if(v->rendered_revision!=v->player.revision && v->player.source==RADIO_FM &&
       v->player.status==PLAYER_PLAYING && fm_frequency_valid(v->player.fm_frequency))
        v->fm_draft=v->player.fm_frequency;
    v->carousel.track=NULL;
    if(v->favorite_list) v->favorite_scroll=lv_obj_get_scroll_y(v->favorite_list);
    if(v->preset_list) v->preset_scroll=lv_obj_get_scroll_y(v->preset_list);
    v->favorite_list=NULL;
    v->preset_list=NULL;
    if(v->web_list) v->web_scroll[v->web_roma]=lv_obj_get_scroll_y(v->web_list);
    v->web_list=NULL;
    if(v->cd_list) v->cd_scroll=lv_obj_get_scroll_y(v->cd_list);
    v->cd_list=NULL;
    if(v->sd_list) v->sd_scroll=lv_obj_get_scroll_y(v->sd_list);
    v->sd_list=NULL;
    int32_t wifi_scroll=v->wifi_list?lv_obj_get_scroll_y(v->wifi_list):0;
    v->wifi_list=NULL;
    int32_t bluetooth_scroll=v->bluetooth_list?lv_obj_get_scroll_y(v->bluetooth_list):0;
    v->bluetooth_list=NULL;
    v->fm_slider_label=NULL;
    v->fm_slider=NULL;
    v->display_slider_label=NULL;
    int32_t settings_scroll=v->settings_list?lv_obj_get_scroll_y(v->settings_list):-1;
    int32_t camera_scroll=v->camera_scroll?lv_obj_get_scroll_y(v->camera_scroll):0;
    v->settings_list=NULL;
    v->camera_scroll=NULL;
    v->camera_preview_image=NULL;
    lv_obj_clean(v->screen);
    lv_image_cache_drop(&v->station_image);
    lv_obj_set_style_bg_color(v->screen,lv_color_hex(UI_PAPER),0);
    lv_obj_remove_flag(v->screen,LV_OBJ_FLAG_SCROLLABLE);
    static const char *const favorite_titles[]={"Preferiti FM","Preferiti DAB","Preferiti Web"};
    const char *title=v->page==PAGE_HOME?"Radio4G":v->page==PAGE_RADIO?
        (v->favorites_open?favorite_titles[v->radio_tab]:"Radio"):
        v->page==PAGE_MUSIC?"Musica":"Impostazioni";
    ui_text(v->screen,title,(v->page==PAGE_DETAIL || v->page>=PAGE_CAMERA)?88:24,17,420,&radio_font_28,UI_INK);
    if(v->page==PAGE_DETAIL || v->page>=PAGE_CAMERA) btn(v->screen,"‹",24,8,48,48,false,GO_BACK);
#ifdef RADIO_UI_LINUX
    ui_text(v->screen,v->fm_real?"FM / DAB / WEB":"AUDIO SIMULATO",764,23,240,&radio_font_18,UI_MUTED);
#else
    ui_text(v->screen,"SIMULAZIONE PC",764,23,240,&radio_font_18,UI_MUTED);
#endif
    lv_obj_t *body=ui_panel(v->screen,24,v->page==PAGE_PHOTO?52:80,976,v->page==PAGE_PHOTO?480:368,UI_PAPER);
    if(v->page==PAGE_HOME) home(body,v);
    else if(v->page==PAGE_RADIO || v->page==PAGE_MUSIC) source_page(v,body);
    else if(v->page==PAGE_MICROPHONE) microphone_view_render(v,body);
    else if(v->page>=PAGE_CAMERA) camera_view_render(v,body);
    else settings(v,body);
    if(v->wifi_list) lv_obj_scroll_to_y(v->wifi_list,wifi_scroll,LV_ANIM_OFF);
    if(v->bluetooth_list) lv_obj_scroll_to_y(v->bluetooth_list,bluetooth_scroll,LV_ANIM_OFF);
    if(v->settings_list && settings_scroll>=0) lv_obj_scroll_to_y(v->settings_list,settings_scroll,LV_ANIM_OFF);
    if(v->camera_scroll) lv_obj_scroll_to_y(v->camera_scroll,camera_scroll,LV_ANIM_OFF);
    lv_obj_t *mini=ui_panel(v->screen,0,464,1024,68,UI_SURFACE);
    if(v->page==PAGE_PHOTO) lv_obj_add_flag(mini,LV_OBJ_FLAG_HIDDEN);
    const app_player_snapshot_t *p=&v->player;
    if(v->microphone_status.busy && v->microphone_status.state!=MIC_LOADING) {
        ui_text(mini,v->microphone_status.state==MIC_PLAYING?"Registrazione in ascolto":"Registrazione microfono",24,22,370,&radio_font_21,UI_INK);
        ui_text(mini,"Stop dalla pagina Microfono. Uscire ferma l'operazione.",410,25,590,&radio_font_18,UI_MUTED);
    } else if(p->status==PLAYER_STOPPED) {
        if(v->artist_card[0] && v->page==v->artist_origin)
            ui_text(mini,v->artist_card,24,22,960,&radio_font_21,UI_INK);
        else {
            ui_text(mini,"Nessuna riproduzione",24,22,330,&radio_font_21,UI_INK);
            ui_text(mini,"Seleziona una stazione o un brano",370,25,610,&radio_font_18,UI_MUTED);
        }
    } else {
        char now[180];
        char frequency[40];
        const char *name=item_name(v,p->source,p->item);
        char cd_track_name[32];
        if(app_runtime_media_available(v->application,RADIO_CD) && p->source==RADIO_CD && v->cd_status.track) {
            snprintf(cd_track_name,sizeof(cd_track_name),"Traccia %u",v->cd_status.track);
            name=cd_track_name;
            for(unsigned i=0;i<v->cd_status.count;++i)
                if(v->cd_status.tracks[i]==v->cd_status.track && v->cd_status.titles[i][0]) {
                    name=v->cd_status.titles[i]; break;
                }
        }
        if(p->source==RADIO_FM) {
            unsigned khz=p->fm_frequency; int direction=0;
            if(!khz) (void)fm_request_decode(p->item,&khz,&direction);
            snprintf(frequency,sizeof(frequency),"%u,%02u MHz",khz/1000,(khz%1000)/10);
            name=frequency;
            if(v->fm_real && khz) {
                const radio_collection_t *fm=&v->catalog->sources[RADIO_FM];
                for(unsigned i=0;i<fm->count;++i) {
                    if(fm->items[i].frequency_khz==khz && fm->items[i].title) {
                        name=fm->items[i].title;
                        break;
                    }
                }
            }
            if(p->status==PLAYER_PLAYING && v->fm_rds && v->fm_rds->valid &&
               v->fm_rds->frequency==khz) name=v->fm_rds->name;
        }
        const char *status=player_status_text(p->status,p->error);
        if(v->web_real && p->source==RADIO_WEB) {
            if(p->status==PLAYER_PLAYING) status="In ascolto Web";
            else if(p->status==PLAYER_ERROR) {
                switch(p->error) {
                    case PLAYER_WEB_TLS: status="Connessione sicura non riuscita"; break;
                    case PLAYER_WEB_CLOCK: status="Ora da verificare per HTTPS"; break;
                    case PLAYER_WEB_FORMAT: status="Formato non supportato"; break;
                    case PLAYER_WEB_NETWORK: status="Stream interrotto / perdita rete"; break;
                    case PLAYER_WEB_UNREACHABLE: status="URL non raggiungibile"; break;
                    default: status="Errore stream / rete"; break;
                }
            }
            else if(p->status==PLAYER_STARTING) status=p->progress==AUDIO_BUFFERING?"Buffering...":
                p->progress==AUDIO_CONNECTED?"Connesso - attesa audio":"Connessione...";
        }
        if(v->fm_real && p->source==RADIO_FM) {
            if(p->status==PLAYER_PLAYING) status="In ascolto FM";
            else if(p->status==PLAYER_ERROR) status="Errore FM";
        }
        if(v->fm_real && p->source==RADIO_DAB) {
            if(p->status==PLAYER_PLAYING) status="In ascolto DAB";
            else if(p->status==PLAYER_ERROR) status="Errore DAB";
            else if(p->status==PLAYER_STARTING) status="Sintonia DAB...";
        }
        if(app_runtime_media_available(v->application,RADIO_CD) && p->source==RADIO_CD) {
            if(v->cd_status.state==CD_PAUSED) status="Pausa CD";
            else if(p->status==PLAYER_PLAYING) status="In ascolto CD";
            else if(p->status==PLAYER_STARTING) status="Lettura CD...";
            else if(p->status==PLAYER_ERROR) status="Errore CD";
        }
        if((p->source==RADIO_CD || p->source==RADIO_WEB) &&
           p->status!=PLAYER_ERROR && p->status!=PLAYER_STOPPING) {
            if(v->output_state==2) status="Bluetooth: attesa cuffie, audio in pausa";
            else if(v->output_state==3) status="In ascolto Bluetooth (da verificare)";
            else if(v->output_state==4) status="Bluetooth: uscita audio non disponibile";
            else if(v->output_state==1 && p->status==PLAYER_PLAYING) status="In ascolto speaker";
        }
        if(app_runtime_media_available(v->application,RADIO_SD) && p->source==RADIO_SD) {
            if(v->sd_play.paused) status="Pausa microSD";
            else if(p->status==PLAYER_PLAYING) status="In ascolto microSD";
            else if(p->status==PLAYER_STARTING) status="Lettura microSD...";
            else if(p->status==PLAYER_ERROR) status=v->sd_play.video_error==SD_VIDEO_ERROR_RUNTIME?
                "Player video non disponibile":v->sd_play.video_error==SD_VIDEO_ERROR_PLAYBACK?
                "Errore riproduzione video":"Errore file / microSD";
        }
        if(p->source==RADIO_FM && p->status==PLAYER_STARTING) status="Sintonia / ricerca...";
        snprintf(now,sizeof(now),"%s · %s   |   %s",radio_source_name(p->source),name,
            status);
        bool can_recognize=app_runtime_feature_available(v->application,APP_FEATURE_MUSIC) && p->status==PLAYER_PLAYING &&
            (p->source==RADIO_WEB || p->source==RADIO_SD || p->source==RADIO_CD);
        btn(mini,v->music_result[0]?v->music_result:now,24,10,can_recognize?592:864,48,false,GO_PLAYING);
        if(can_recognize) btn(mini,v->music_query[0]?"Cerca su YouTube":"Riconosci canzone",
            632,10,262,48,false,v->music_query[0]?ARTIST_SEARCH:RECOGNIZE_MUSIC);
        btn(mini,"■",920,10,80,48,false,STOP);
    }
    lv_obj_t *nav=ui_panel(v->screen,0,532,1024,68,UI_PAPER);
    const char *const names[]={"⌂  Home","◉  Radio","♫  Musica","⚙  Impostazioni"};
    for(unsigned i=0;i<4;++i)
        btn(nav,names[i],16+(int)i*252,8,240,52,v->page==(ui_page_t)i||(i==3&&v->page==PAGE_DETAIL),GO_HOME+i);
    overlays(v);
    if(v->sd_play.video && v->sd_play.playing && p->owned && v->controls.power==CONTROL_AWAKE) {
        lv_obj_t *surface=lv_obj_create(v->screen);
        lv_obj_remove_style_all(surface); lv_obj_set_size(surface,1024,600);
        lv_obj_remove_flag(surface,LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(surface,LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(surface,video_touch,LV_EVENT_CLICKED,v);
    } else v->video_controls=false;
    v->dirty=false;
    v->rendered_revision=p->revision;
    v->rendered_controls=v->controls.revision;
    lv_obj_update_layout(v->screen);
}
bool radio_view_destroy(radio_view_t *v)
{
    ui_form_close(&v->form);
    lv_obj_clean(v->screen);
    lv_obj_set_user_data(v->screen,NULL);
    /* Browser reaping belongs to the supervised service worker.  A retained
     * session must keep its buffers and make display cleanup uncertain. */
    bool browser_safe=!app_runtime_browser_bound(v->application);
    free(v->camera_pixels); v->camera_pixels=NULL;
    return browser_safe;
}
void radio_view_microphone_state(radio_view_t *v,mic_snapshot_t snapshot)
{
    if(snapshot.revision!=v->microphone_status.revision) {
        if(snapshot.count>v->microphone_status.count) v->microphone_selected=snapshot.count-1;
        v->microphone_status=snapshot; v->dirty=true;
    }
}
bool radio_view_camera_state(radio_view_t *v,const cam_snapshot_t *status,
                             const cam_pixels_t *pixels,uint32_t preview_number)
{
    if(!status) {
        v->camera_available=false; v->dirty=true; return true;
    }
    if(!v->camera_pixels) {
        v->camera_pixels=malloc(sizeof(*v->camera_pixels));
        if(!v->camera_pixels) return false;
    }
    if(v->page==PAGE_CAMERA && v->camera_available && v->camera_preview_image &&
       !v->dirty && pixels && preview_number &&
       !memcmp(status,&v->camera_status,sizeof(*status))) {
        memcpy(v->camera_pixels->preview,pixels->preview,CAM_PREVIEW_BYTES);
        v->camera_preview_number=preview_number;
        lv_image_cache_drop(&v->camera_images[CAM_MAX+1]);
        lv_obj_invalidate(v->camera_preview_image);
        return true;
    }
    uint32_t now=lv_tick_get();
    if(v->page==PAGE_CAMERA && pixels && pixels->advanced_gallery &&
       status->state==CAM_SAVE && status->request>v->camera_last_flash) {
        v->camera_last_flash=status->request; v->camera_flash_until=now+130;
    }
    if(status->completed>v->camera_last_completed) {
        v->camera_last_completed=status->completed;
        if(!pixels || !pixels->advanced_gallery) {
            v->camera_flash_until=now+130; v->camera_photo_until=now+950;
        }
    }
    v->camera_available=true;
    v->camera_status=*status;
    if(pixels) memcpy(v->camera_pixels,pixels,sizeof(*pixels));
    v->camera_preview_number=preview_number;
    v->dirty=true;
    return true;
}
void radio_view_network_state(radio_view_t *v,const cellular_state_t *cellular,
                              const wifi_state_t *wifi,const bt_state_t *bluetooth)
{
    bool lte_detail=v->page==PAGE_DETAIL && v->detail==8;
    if(v->cellular_available!=(cellular!=NULL) || (!lte_detail &&
       (v->wifi_available!=(wifi!=NULL) || v->bluetooth_available!=(bluetooth!=NULL)))) v->dirty=true;
    if(cellular) {
        if(!v->cellular_available || memcmp(&v->cellular,cellular,sizeof(*cellular))) v->dirty=true;
        v->cellular=*cellular;
    }
    if(wifi) {
        if(!lte_detail && (!v->wifi_available || memcmp(&v->wifi,wifi,sizeof(*wifi)))) v->dirty=true;
        v->wifi=*wifi;
    }
    if(bluetooth) {
        if(!lte_detail && (!v->bluetooth_available || memcmp(&v->bluetooth,bluetooth,sizeof(*bluetooth)))) v->dirty=true;
        v->bluetooth=*bluetooth;
    }
    v->cellular_available=cellular!=NULL;
    v->wifi_available=wifi!=NULL;
    v->bluetooth_available=bluetooth!=NULL;
}
