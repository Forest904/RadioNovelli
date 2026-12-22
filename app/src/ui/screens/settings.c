#include "src/ui/screens/internal.h"

static const char *const sections[] = {"Display", "Data e ora", "Uscite audio", "Wi-Fi", "Bluetooth", "Diagnostica"};
static const char *const values[] = {"Luminosità e timeout", "Impostazione manuale", "Speaker, cuffie e Bluetooth", "Non connesso", "Nessuna cuffia connessa", "Stato del sistema"};

static const char *diagnostic_player_error(player_error_t error)
{
    static const char *const names[]={"nessuno","avvio fallito","timeout avvio","riproduzione fallita",
        "rilascio fallito","Web irraggiungibile","errore TLS","ora Web incerta",
        "formato Web","rete Web interrotta"};
    return (unsigned)error<sizeof(names)/sizeof(*names)?names[error]:"errore sconosciuto";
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
lv_obj_t *screen_radio_slider(lv_obj_t *parent,int y,int maximum,int value,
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

static void cellular_button(radio_view_t *v,lv_obj_t *body,const char *text,int x,int y,int w,
    intptr_t action,cellular_action_t request)
{
    lv_obj_t *button=ui_button(body,text,x,y,w,52,false,screen_on_action,action);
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
    if(u->busy && !u->installing) {
        char download[96];
        if(u->download_percent<100)
            snprintf(download,sizeof(download),"Download in corso · %u%%",u->download_percent);
        else snprintf(download,sizeof(download),"Verifica del download");
        ui_text(body,download,0,211,976,&radio_font_18,UI_MUTED);
    } else ui_text(body,status,0,211,976,&radio_font_18,UI_MUTED);
    bool idle=!u->busy && !u->checking;
    lv_obj_t *check=screen_state_button(body,"Verifica aggiornamenti",0,269,350,52,false,RELEASE_CHECK);
    if(!u->configured || !u->online || !idle) lv_obj_add_state(check,LV_STATE_DISABLED);
    if(u->available[0]) {
        lv_obj_t *apply=screen_state_button(body,u->staged?"Installa":"Scarica",370,269,260,52,
            false,u->staged?RELEASE_INSTALL:RELEASE_DOWNLOAD);
        if(!idle || u->check_failed || (!u->online && !u->staged))
            lv_obj_add_state(apply,LV_STATE_DISABLED);
    }
    if(u->support_available && app_runtime_feature_available(v->application,APP_FEATURE_SUPPORT)) {
        screen_btn(body,u->support_enabled?"Disattiva assistenza":"Consenti assistenza per 30 min",
            0,326,400,44,false,SUPPORT_TOGGLE);
        char assistance[112];
        snprintf(assistance,sizeof(assistance),"%s · ID %s",
            u->support_enabled?(u->support_sent?"Report tecnico inviato":"In attesa di richieste"):
            "Invio di eventi tecnici su richiesta",u->support_id);
        ui_text(body,assistance,420,336,550,&radio_font_18,UI_MUTED);
    }
}
void screen_settings(radio_view_t *v, lv_obj_t *body)
{
    if(v->page==PAGE_DETAIL && v->detail==EQUALIZER_DETAIL) {
        screen_equalizer_settings(v,body);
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
        if(c->busy) { screen_btn(body,"Annulla e spegni",0,190,400,52,false,CELL_ABORT); return; }
        cellular_button(v,body,"Attiva modem",0,190,300,CELL_ON,CELL_ENABLE);
        cellular_button(v,body,"Imposta APN",320,190,300,CELL_APN_EDIT,CELL_SET_APN);
        if(c->phase==CELL_PIN) screen_btn(body,"Inserisci PIN",640,190,300,52,false,CELL_PIN_EDIT);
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
        lv_obj_t *search=screen_state_button(body,s->busy?"Annulla":"Cerca dispositivi",680,0,296,48,false,s->busy?BT_ABORT:BT_SEARCH);
        if(s->cleanup_failed || (!s->available && !s->busy) || (s->busy && (s->phase==BT_FORGETTING || s->phase==BT_DISCONNECTING))) lv_obj_add_state(search,LV_STATE_DISABLED);
        ui_text(body,s->message,0,50,976,&radio_font_18,UI_INK);
        int selected=bt_find(s,v->bluetooth_selected);
        if(v->bluetooth_forget_confirm) {
            char question[180]; snprintf(question,sizeof(question),"Dimenticare %s? L'associazione verra rimossa.",selected>=0?s->devices[selected].name:"il dispositivo selezionato");
            ui_text(body,question,0,124,976,&radio_font_21,UI_INK);
            lv_obj_t *yes=screen_state_button(body,"Dimentica",0,204,300,52,false,BT_REMOVE_YES);
            if(selected<0 || s->busy || !s->available) lv_obj_add_state(yes,LV_STATE_DISABLED);
            screen_btn(body,"Annulla",324,204,300,52,false,BT_REMOVE_NO);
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
            lv_obj_t *button=screen_state_button(list,row,0,(int)i*64,952,60,(int)i==selected,BT_ROW_BASE+i);
            lv_obj_t *label=lv_obj_get_child(button,0);
            lv_obj_set_height(label,56); lv_label_set_long_mode(label,LV_LABEL_LONG_DOT); lv_obj_center(label);
            if(s->busy) lv_obj_add_state(button,LV_STATE_DISABLED);
        }
        const bt_device_t *d=selected>=0?&s->devices[selected]:NULL;
        const char *names[]={"Associa","Connetti","Disconnetti","Dimentica"};
        intptr_t actions[]={BT_ASSOCIATE,BT_LINK,BT_UNLINK,BT_REMOVE};
        bool enabled[]={d && !d->paired,d && d->paired && !d->pcm,d && d->connected,d!=NULL};
        for(unsigned i=0;i<4;i++) {
            lv_obj_t *button=screen_state_button(body,names[i],(int)i*246,262,238,48,false,actions[i]);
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
            screen_btn(body,"Indietro",752,0,224,44,false,WIFI_EDIT_BACK);
            snprintf(label,sizeof(label),"Rete: %s",n->ssid[0]?n->ssid:"inserisci SSID");
            screen_btn(body,label,0,55,476,48,false,WIFI_EDIT_SSID);
            snprintf(label,sizeof(label),"Sicurezza: %s",wifi_security_name(n->security));
            screen_btn(body,label,492,55,484,48,false,WIFI_SECURITY);
            if(wifi_is_enterprise(n)) {
                static const char *const methods[]={"PEAP / MSCHAPv2","TTLS / PAP","TTLS / MSCHAPv2","TLS / certificato"};
                screen_btn(body,methods[n->eap],0,110,476,48,false,WIFI_EAP_METHOD);
                snprintf(label,sizeof(label),"Identita: %s",n->identity); screen_btn(body,label,492,110,484,48,false,WIFI_IDENTITY);
                snprintf(label,sizeof(label),"Anonima: %s",n->anonymous[0]?n->anonymous:"nessuna"); screen_btn(body,label,0,165,476,48,false,WIFI_ANONYMOUS);
                snprintf(label,sizeof(label),"Server: %s",n->domain); screen_btn(body,label,492,165,484,48,false,WIFI_DOMAIN);
                snprintf(label,sizeof(label),"Certificati: %s",n->certificate); screen_btn(body,label,0,220,476,48,false,WIFI_CERTIFICATE);
                ui_text(body,"CA e dominio obbligatori. Verifica Data e ora.",492,224,484,&radio_font_18,UI_MUTED);
            } else if(n->security==WIFI_WEP) {
                screen_btn(body,n->wep_shared?"Autenticazione: Shared Key":"Autenticazione: Open System",0,110,476,48,false,WIFI_WEP_AUTH);
                snprintf(label,sizeof(label),"Indice chiave: %u",n->wep_index+1); screen_btn(body,label,492,110,484,48,false,WIFI_WEP_INDEX);
                ui_text(body,"WEP e obsoleto. Usare solo per compatibilita.",0,180,976,&radio_font_18,UI_MUTED);
            } else if(n->security==WIFI_WPA2 && v->wifi_manual) {
                screen_btn(body,n->tkip?"AES + TKIP (legacy)":"AES / CCMP",0,110,476,48,false,WIFI_CIPHER);
            }
            ui_text(body,v->wifi_notice,0,278,976,&radio_font_18,UI_INK);
            screen_btn(body,"Connetti",0,316,300,48,false,WIFI_SUBMIT);
            return;
        }
        ui_text(body,"Wi-Fi",0,0,200,&radio_font_28,UI_INK);
        char info[256]; snprintf(info,sizeof(info),"%s%s%s%s%s",w->connected_ssid,
            w->connected_ssid[0]?": ":"",w->message,w->address[0]?"  IP ":"",w->address);
        ui_text(body,info,0,48,976,&radio_font_18,UI_INK);
        screen_btn(body,"Rete nascosta",220,0,280,44,false,WIFI_ADD);
        if(v->wifi_forget_confirm) {
            ui_text(body,"Disconnettere e dimenticare la rete?",0,120,950,&radio_font_21,UI_INK);
            screen_btn(body,"Dimentica",0,190,300,56,false,WIFI_CONFIRM);
            screen_btn(body,"Annulla",324,190,300,56,false,WIFI_CANCEL);
            return;
        }
        lv_obj_t *search=ui_button(body,"Cerca reti",520,0,216,44,false,screen_on_action,WIFI_SEARCH);
        if(w->busy || w->fault) lv_obj_add_state(search,LV_STATE_DISABLED);
        screen_btn(body,w->busy?"Annulla":"Dimentica",752,0,224,44,false,WIFI_REMOVE);
        lv_obj_t *list=ui_panel(body,0,98,976,168,UI_PAPER);
        v->wifi_list=list;
        lv_obj_add_flag(list,LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scroll_dir(list,LV_DIR_VER);
        lv_obj_set_scrollbar_mode(list,LV_SCROLLBAR_MODE_ON);
        for(unsigned i=0;i<w->count;++i) {
            char row[140]; snprintf(row,sizeof(row),"%s%s%s   %d dBm   %s",w->networks[i].ssid,
                w->networks[i].hex[0]?"":"  ",w->networks[i].hex[0]?"":w->networks[i].bssid,
                w->networks[i].signal,wifi_security_name(w->networks[i].security));
            lv_obj_t *b=ui_button(list,row,0,(int)i*58,952,52,false,screen_on_action,WIFI_NET_BASE+i);
            if(w->busy || w->connected || w->fault || !w->networks[i].supported) lv_obj_add_state(b,LV_STATE_DISABLED);
        }
        if(w->connected) {
            const char *internet=w->internet==WIFI_INTERNET_AVAILABLE?"Internet disponibile":
                w->internet==WIFI_INTERNET_PORTAL?"Accesso richiesto":
                w->internet==WIFI_INTERNET_UNKNOWN?"Internet da verificare":"Verifica in corso";
            ui_text(body,internet,0,284,430,&radio_font_21,UI_INK);
            if(w->negotiated[0]) ui_text(body,w->negotiated,0,322,430,&radio_font_18,UI_MUTED);
            if(!w->busy && (w->internet==WIFI_INTERNET_PORTAL || w->internet==WIFI_INTERNET_UNKNOWN))
                screen_btn(body,"Accedi alla rete",446,285,250,48,false,WIFI_PORTAL);
            if(!w->busy && w->internet!=WIFI_INTERNET_CHECKING && w->internet!=WIFI_INTERNET_IDLE)
                screen_btn(body,"Verifica Internet",720,285,256,48,false,WIFI_INTERNET_RECHECK);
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
            screen_btn(v->settings_list,row,0,(int)i*60,960,52,v->settings_focus==i,DETAIL_BASE+i);
        }
        screen_btn(v->settings_list,"Aggiornamenti",0,360,960,52,v->settings_focus==6,OPEN_UPDATES);
        screen_btn(v->settings_list,"Camera - Scatta e galleria",0,420,960,52,v->settings_focus==7,DETAIL_BASE+6);
        screen_btn(v->settings_list,"Microfono - Registra e ascolta",0,480,960,52,v->settings_focus==8,DETAIL_BASE+7);
        const char *lte_status=!v->cellular_available?"Non disponibile":
            v->cellular.busy?"Operazione in corso":v->cellular.phase==CELL_ONLINE?"Connesso":"Non connesso";
        char lte_row[80];
        snprintf(lte_row,sizeof(lte_row),"Dati mobili  ·  %s   ›",lte_status);
        screen_btn(v->settings_list,lte_row,0,540,960,52,v->settings_focus==9,CELL_PAGE);
        bool youtube=app_runtime_youtube_available(v->application);
        if(youtube) screen_btn(v->settings_list,"Cerca su YouTube",0,600,960,52,v->settings_focus==10,OPEN_YOUTUBE);
        screen_btn(v->settings_list,"Browser - Internet e ricerca",0,youtube?660:600,960,52,
            v->settings_focus==(youtube?11u:10u),DETAIL_BASE+9);
        screen_btn(v->settings_list,"Equalizzatore",0,youtube?720:660,960,52,
            v->settings_focus==(youtube?12u:11u),OPEN_EQUALIZER);
        if(v->settings_focus>=6) lv_obj_scroll_to_y(v->settings_list,(v->settings_focus-5)*60,LV_ANIM_OFF);
    } else {
        ui_text(body,sections[v->detail],0,8,976,&radio_font_28,UI_INK);
        if(v->detail==2) { screen_audio_settings(v,body); return; }
        if(v->detail==0) {
            char setting[80];
            unsigned level=v->brightness? v->brightness/10-7:0;
            snprintf(setting,sizeof(setting),"Luminosita: livello %u/4",level+1);
            v->display_slider_label=ui_text(body,setting,0,66,976,&radio_font_21,UI_INK);
            (void)screen_radio_slider(body,132,3,(int32_t)level,display_slider_event,v);
            char timeout[90];
            snprintf(timeout,sizeof(timeout),"Timeout %u s (tocca per cambiare)",v->timeout_seconds);
            screen_btn(body,timeout,0,184,976,52,false,DISPLAY_TIMEOUT_NEXT);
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
            screen_btn(body,v->timezone?"Imposta ora UTC":"Imposta ora italiana",0,224,470,52,false,TIME_EDIT);
            screen_btn(body,"Rileggi",490,224,230,52,false,TIME_REFRESH);
            screen_btn(body,"Confermo ora verificata",0,282,470,52,false,TIME_ATTEST);
            screen_btn(body,"Aggiorna ora da Internet",490,282,470,52,false,TIME_NETWORK);
            ui_text(body,v->time_busy?"Operazione ora in corso":v->time_status.error[0]?v->time_status.error:
                v->time_failed?"Operazione ora non riuscita":
                "Conferma solo dopo confronto con una fonte esterna affidabile.",0,342,976,&radio_font_18,UI_MUTED);
            screen_btn(body,v->timezone?"Fuso orario: UTC":"Fuso orario: Italia",0,394,470,52,false,TIME_ZONE_NEXT);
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
            screen_btn(body,"Rileggi stati",0,220,300,52,false,TIME_REFRESH);
            if(v->fm_real) {
                app_scan_snapshot_t scan=app_runtime_scan_snapshot(v->application);
                screen_btn(body,scan.running?"Interrompi scansione FM":"Aggiorna stazioni FM",
                    320,220,500,52,false,scan.running?STOP:FM_RESCAN);
                ui_text(body,scan.running?"Scansione silenziosa in corso":
                    scan.cache_error?"Cache non salvata/valida: dati precedenti conservati":
                    scan.failed?"Scansione interrotta da un errore":
                    scan.cache_loaded?"Elenco salvato. Aggiorna per verificare la ricezione":
                    scan.complete?"Catalogo FM aggiornato":"Scansione FM in attesa",
                    0,288,976,&radio_font_18,UI_MUTED);
            } else {
                screen_btn(body,"Aggiorna ora da Internet",320,220,390,52,false,TIME_NETWORK);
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
            screen_btn(body,"Prova inserimento password",0,194,500,56,false,EDIT_PASSWORD);
            ui_text(body,v->password_tested?"Inserimento riuscito. Password scartata.":
                "Prova tastiera: nessuna connessione o salvataggio.",0,272,976,&radio_font_18,UI_MUTED);
        }
        if(v->detail==5 && v->fm_real) {
            app_scan_snapshot_t scan=app_runtime_scan_snapshot(v->application);
            screen_btn(body,scan.running?"Interrompi scansione FM":"Aggiorna stazioni FM",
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
