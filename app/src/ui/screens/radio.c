#include "src/ui/screens/internal.h"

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
    (void)screen_view_play(v,RADIO_FM,item,lv_tick_get());
    v->dirty=true;
}

static favorite_catalog_t station_catalog(const radio_view_t *v)
{
    return (favorite_catalog_t){.radio=v->catalog,.web=v->web,.dab=v->dab_favorite_keys,
        .dab_count=v->dab_favorite_count,.dab_verified=!v->dab_legacy_unverified};
}

static const fm_rds_t *station_rds(const radio_view_t *v,unsigned khz)
{
    return v->fm_rds && v->fm_rds->valid && v->fm_rds->frequency==khz?v->fm_rds:NULL;
}

static void station_activate(void *context,unsigned index,unsigned khz,bool favorite)
{
    radio_view_t *v=context;
    radio_source_t source=v->carousel_source;
    if(v->controls.power!=CONTROL_AWAKE || v->page!=PAGE_RADIO || v->radio_tab!=source) return;
    if(source==RADIO_WEB) {
        if(!v->web || index>=v->web->count) return;
    } else {
        const radio_item_t *station=radio_catalog_item(v->catalog,source,index);
        if(!station || (source==RADIO_FM && station->frequency_khz!=khz)) return;
    }
    v->focus[source]=index;
    v->favorite_notice=NULL;
    if(favorite) {
        unsigned rank=v->favorite_by_index[index];
        favorite_t entry;
        if(rank) {
            (void)app_runtime_favorite_remove(v->application,source,rank-1);
        } else if(favorite_capture(station_catalog(v),source,index,0,NULL,&entry)) {
            personal_add_t result=app_runtime_favorite_add(v->application,source,&entry);
            if(result==PERSONAL_FULL) v->favorite_notice="Preferiti al completo";
        }
        v->station_reveal[source]=true;
    } else {
        unsigned item=source==RADIO_FM && v->fm_real?fm_request(khz,0):index;
        if(source==RADIO_WEB && v->web_real)
            (void)app_runtime_web_select_index(v->application,index);
        if(source!=RADIO_WEB || v->web_real)
            (void)screen_view_play(v,source,item,lv_tick_get());
    }
    v->dirty=true;
    radio_view_publish_navigation(v);
}

void radio_view_prepare_web_catalog_change(radio_view_t *v)
{
    if(v->carousel_source==RADIO_WEB) station_carousel_invalidate_items(&v->station_carousel);
    station_carousel_invalidate_art(&v->station_carousel);
    v->station_scroll[RADIO_WEB]=0;
}

static station_card_model_t station_card_model(void *context,unsigned position)
{
    radio_view_t *v=context;
    const radio_source_t source=v->carousel_source;
    unsigned index=v->station_order[position];
    const radio_item_t *station=radio_catalog_item(v->catalog,source,index);
    unsigned khz=source==RADIO_FM && station?station->frequency_khz:0;
    const fm_rds_t *rds=source==RADIO_FM?station_rds(v,khz):NULL;
    const char *id=source==RADIO_WEB?v->web->stations[index].id:NULL;
    const personal_status_t favorite_status=v->personal.status[PERSONAL_FAVORITES];
    station_card_model_t item={.index=index,.frequency=khz,
        .name=rds && rds->name[0]?rds->name:screen_item_name(v,source,index),
        .focused=v->focus[source]==index,.favorite=v->favorite_by_index[index]!=0,
        .playing=v->player.status==PLAYER_PLAYING && v->player.source==source &&
            (source==RADIO_FM && v->fm_real?v->player.fm_frequency==khz:v->player.item==index),
        .favorite_locked=v->personal.busy || favorite_status==PERSONAL_FAILED ||
            favorite_status==PERSONAL_READONLY || (source==RADIO_DAB && index>=v->dab_favorite_count)};
    if(id || rds)
        item.art=app_runtime_station_art(v->application,id,rds,&item.art_size,&item.art_width,&item.art_height);
    return item;
}

static unsigned station_order(radio_view_t *v,radio_source_t source)
{
    const favorite_list_t *favorites=&v->personal.favorites[source];
    favorite_catalog_t catalog=station_catalog(v);
    unsigned count=source==RADIO_WEB?(v->web?v->web->count:0):v->catalog->sources[source].count;
    if(count>WEB_MAX_STATIONS) count=WEB_MAX_STATIONS;
    memset(v->favorite_by_index,0,count);
    unsigned position=0;
    for(unsigned i=favorites->count;i>0;--i) {
        unsigned index;
        const favorite_t *entry=&favorites->entries[i-1];
        const char *name;
        if(source==RADIO_FM) {
            for(index=0;index<count;++index)
                if(v->catalog->sources[source].items[index].frequency_khz==entry->khz) break;
        } else {
            /* Matching the persisted fingerprint is safe for ordering even
             * while playback is waiting for tuner verification. */
            catalog.dab_verified=true;
            if(favorite_resolve(catalog,source,entry,&index,&name)!=FAVORITE_AVAILABLE) continue;
        }
        if(index>=count || v->favorite_by_index[index]) continue;
        v->favorite_by_index[index]=(uint8_t)i;
        v->station_order[position++]=(uint16_t)index;
    }
    for(unsigned index=0;index<count;++index)
        if(!v->favorite_by_index[index]) v->station_order[position++]=(uint16_t)index;
    return count;
}

static void render_station_carousel(radio_view_t *v,lv_obj_t *body,radio_source_t source)
{
    unsigned count=station_order(v,source);
    if(!count) {
        const char *empty=source==RADIO_WEB?
            (!v->web || v->web->status==WEB_ABSENT?"Catalogo ufficiale non disponibile":
             v->web->status==WEB_INVALID?"Catalogo ufficiale non valido":"Catalogo ufficiale vuoto"):
            source==RADIO_FM?"Nessuna stazione FM rilevata":"Nessun servizio DAB rilevato";
        ui_text(body,empty,0,126,930,&radio_font_21,UI_MUTED);
        return;
    }
    int32_t scroll=v->station_scroll[source];
    if(v->station_reveal[source]) {
        for(unsigned i=0;i<count;++i) if(v->station_order[i]==v->focus[source]) {
            scroll=(int32_t)i*STATION_CARD_STEP;
            break;
        }
        v->station_reveal[source]=false;
    }
    v->carousel_source=source;
    station_carousel_create(&v->station_carousel,body,count,scroll,
        source==RADIO_WEB?LV_SYMBOL_WIFI:LV_SYMBOL_AUDIO,
        (station_carousel_port_t){v,station_card_model,station_activate});
}

void screen_radio_page(radio_view_t *v,lv_obj_t *body)
{
    v->dab_revision=app_runtime_dab_status(v->application).revision;
    app_scan_snapshot_t scan=app_runtime_scan_snapshot(v->application);
    bool busy=scan.running || app_runtime_scan_rescan_pending(v->application);
    radio_source_t source=v->radio_tab;
    const char *labels[]={"FM","DAB","Web"};
    for(unsigned i=RADIO_FM;i<=RADIO_WEB;++i)
        screen_btn(body,labels[i],(int)i*152,0,140,48,source==i,TAB_BASE+i);
    if(source==RADIO_DAB && v->dab_scan_confirm) {
        ui_text(body,"La scansione aggiorna i servizi DAB. Se la interrompi, resta disponibile l'elenco salvato.",
            24,90,900,&radio_font_21,UI_INK);
        screen_btn(body,"Avvia scansione DAB",24,180,450,56,false,DAB_SCAN_CONFIRM);
        screen_btn(body,"Indietro",500,180,450,56,false,DAB_SCAN_BACK);
        return;
    }
    if(source==RADIO_FM && v->fm_manual) {
        screen_btn(body,"Torna alle stazioni",0,54,270,44,false,FM_MANUAL);
        v->fm_slider_label=ui_text(body,"",8,98,950,&radio_font_21,UI_INK);
        lv_label_set_text_fmt(v->fm_slider_label,"%u,%02u MHz",v->fm_draft/1000,(v->fm_draft%1000)/10);
        v->fm_slider=screen_radio_slider(body,154,(FM_MAX_KHZ-FM_MIN_KHZ)/FM_STEP_KHZ,
            (int32_t)((v->fm_draft-FM_MIN_KHZ)/FM_STEP_KHZ),fm_slider_event,v);
        lv_obj_add_event_cb(v->fm_slider,fm_slider_event,LV_EVENT_RELEASED,v);
        return;
    }
    if(v->fm_real && source!=RADIO_WEB) {
        screen_btn(body,busy?"Interrompi":"Scansione",0,55,144,42,false,
            busy?STOP:source==RADIO_FM?FM_RESCAN:DAB_SCAN);
        screen_btn(body,source==RADIO_FM?"Sintonia":"Rileggi",156,55,144,42,false,
            source==RADIO_FM?FM_MANUAL:DAB_REFRESH);
    }
    render_station_carousel(v,body,source);
    personal_status_t favorite_status=v->personal.status[PERSONAL_FAVORITES];
    const char *notice=favorite_status==PERSONAL_FAILED?"Salvataggio preferiti non confermato":
        favorite_status==PERSONAL_READONLY?"Preferiti in sola lettura":
        favorite_status==PERSONAL_PENDING?"Salvataggio preferiti…":v->favorite_notice;
    if(!notice && source==RADIO_DAB && app_runtime_dab_status(v->application).cache_error) notice="Errore nella cache DAB";
    if(!notice && source!=RADIO_WEB && scan.failed) notice="Scansione non completata";
    if(!notice && source==RADIO_DAB && v->dab_legacy_unverified) notice="Rileggi i servizi DAB per verificare l'elenco";
    if(notice) ui_text(body,notice,0,334,976,&radio_font_18,UI_MUTED);
}
