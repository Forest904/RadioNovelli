#include "ui/personal.h"
#include "ui/theme.h"
#include "application/radio_favorites.h"
#include <stdio.h>
#include <string.h>

enum {
    FAV_OPEN=1,FAV_CLOSE,FAV_SAVE,FAV_SAVE_PLAYING,FAV_EDIT,FAV_UP,FAV_DOWN,FAV_REMOVE,
    PRESET_EDIT,PRESET_NEW,PRESET_REPLACE,PRESET_REMOVE,
    FAV_ROW=32,PRESET_ROW=FAV_ROW+FAVORITES_MAX
};

static favorite_catalog_t catalogs(const radio_view_t *v)
{
    return (favorite_catalog_t){.radio=v->catalog,.web=v->web,.dab=v->dab_favorite_keys,
        .dab_count=v->dab_favorite_count,.dab_verified=!v->dab_legacy_unverified};
}

static bool editable(const radio_view_t *v,personal_record_t kind)
{
    return !v->personal.busy && v->personal.status[kind]!=PERSONAL_READONLY &&
        v->personal.status[kind]!=PERSONAL_FAILED;
}

static void edited(radio_view_t *v,personal_record_t kind)
{
    (void)kind;
    v->personal=app_runtime_personal_snapshot(v->application);
}

static const char *save_message(const radio_view_t *v,personal_record_t kind,const char *notice)
{
    if(v->personal.status[kind]==PERSONAL_PENDING) return "Salvataggio in corso…";
    if(v->personal.status[kind]==PERSONAL_FAILED) return "Salvataggio non confermato";
    if(v->personal.status[kind]==PERSONAL_READONLY) return "Dati in sola lettura";
    return notice?notice:v->personal.status[kind]==PERSONAL_SAVED?"Salvato":"";
}

static bool capture(radio_view_t *v,bool playing,favorite_t *entry)
{
    radio_source_t source=v->radio_tab;
    unsigned index=v->focus[source],khz=0;
    const char *rds=NULL;
    if(playing) {
        const app_player_snapshot_t *p=&v->player;
        if(p->status!=PLAYER_PLAYING || p->source!=source) return false;
        index=p->item;
        if(source==RADIO_FM) {
            khz=p->fm_frequency;
            if(!khz) return false;
            index=v->catalog->sources[RADIO_FM].count;
            for(unsigned i=0;i<index;++i)
                if(v->catalog->sources[RADIO_FM].items[i].frequency_khz==khz) { index=i; break; }
            if(v->fm_rds && v->fm_rds->valid && v->fm_rds->frequency==khz) rds=v->fm_rds->name;
        } else if(source==RADIO_DAB && v->dab_legacy_unverified) return false;
    } else if(source==RADIO_WEB) {
        if(!v->web || !v->web->has_selection) return false;
        index=v->web->selected;
    }
    return favorite_capture(catalogs(v),source,index,khz,rds,entry);
}

static void save_favorite(radio_view_t *v,bool playing)
{
    favorite_t entry;
    if(!editable(v,PERSONAL_FAVORITES) || !capture(v,playing,&entry)) return;
    switch(app_runtime_favorite_add(v->application,v->radio_tab,&entry)) {
    case PERSONAL_ADDED: v->favorite_notice=NULL; edited(v,PERSONAL_FAVORITES); break;
    case PERSONAL_DUPLICATE: v->favorite_notice="Già nei preferiti"; break;
    case PERSONAL_FULL: v->favorite_notice="Lista piena. Rimuovi un preferito per aggiungerne uno."; break;
    case PERSONAL_INVALID: break;
    }
}

static void play_favorite(radio_view_t *v,const favorite_t *entry)
{
    const char *name;
    unsigned item;
    if(favorite_resolve(catalogs(v),v->radio_tab,entry,&item,&name)!=FAVORITE_AVAILABLE) return;
    if(v->radio_tab==RADIO_WEB && v->web) {
        (void)app_runtime_web_select_index(v->application,item);
    }
    bool accepted=app_runtime_play(v->application,v->radio_tab,item,lv_tick_get(),(app_play_guard_t){
        .dab_legacy_unverified=v->dab_legacy_unverified,.dab_revision=app_runtime_dab_status(v->application).revision,
        .web_network_busy=v->cellular_available &&
            (v->cellular.busy || app_runtime_cellular_pending(v->application))});
    v->favorite_notice=accepted?NULL:"Ascolto temporaneamente non disponibile";
}

static void preset_name(void *context,const char *name)
{
    radio_view_t *v=context;
    if(!editable(v,PERSONAL_PRESETS)) return;
    eq_preset_t preset={0};
    if(strlen(name)>=sizeof(preset.name)) {
        v->preset_notice="Nome troppo lungo (massimo 64 byte)";
    } else {
        strcpy(preset.name,name);
        memcpy(preset.curve,v->eq.curve,sizeof(preset.curve));
        switch(app_runtime_preset_add(v->application,&preset)) {
        case PERSONAL_ADDED: v->preset_notice=NULL; edited(v,PERSONAL_PRESETS); break;
        case PERSONAL_DUPLICATE: v->preset_notice="Nome già usato. Seleziona il preset da sostituire."; break;
        case PERSONAL_FULL: v->preset_notice="Elenco pieno. Sostituisci o rimuovi un preset."; break;
        case PERSONAL_INVALID: v->preset_notice="Nome non valido"; break;
        }
    }
    v->dirty=true;
}

static void preset_action(radio_view_t *v,int action)
{
    eq_preset_list_t *list=&v->personal.presets;
    unsigned index=v->preset_selection;
    if(action>=PRESET_ROW && (unsigned)(action-PRESET_ROW)<list->count) {
        index=(unsigned)(action-PRESET_ROW);
        if(v->presets_edit) v->preset_selection=index;
        else {
            (void)app_runtime_preset_apply(v->application,index);
            v->eq=app_runtime_preferences_snapshot(v->application).eq;
            v->preset_notice="Preset applicato";
        }
    } else if(action==PRESET_EDIT) {
        v->presets_edit=!v->presets_edit;
        v->preset_selection=0;
    } else if(editable(v,PERSONAL_PRESETS)) {
        if(action==PRESET_NEW) {
            ui_form_open(&v->form,FORM_NAME,"Nome del preset",preset_name,v);
            return;
        }
        if(index<list->count && action==PRESET_REPLACE && app_runtime_preset_replace(v->application,index)) {
            v->preset_notice=NULL;
            edited(v,PERSONAL_PRESETS);
        }
        if(action==PRESET_REMOVE && app_runtime_preset_remove(v->application,index)) {
            edited(v,PERSONAL_PRESETS);
            v->preset_selection=index<list->count?index:list->count?list->count-1:0;
            v->preset_notice=NULL;
        }
    }
}

static void favorite_action(radio_view_t *v,int action)
{
    favorite_list_t *list=&v->personal.favorites[v->radio_tab];
    unsigned index=v->favorite_selection;
    if(action>=FAV_ROW && (unsigned)(action-FAV_ROW)<list->count) {
        index=(unsigned)(action-FAV_ROW);
        if(v->favorites_edit) v->favorite_selection=index;
        else play_favorite(v,&list->entries[index]);
    } else if(action==FAV_OPEN || action==FAV_CLOSE) {
        v->favorites_open=action==FAV_OPEN;
        v->favorites_edit=false;
        v->favorite_selection=0;
        v->favorite_scroll=0;
        v->favorite_notice=NULL;
    } else if(action==FAV_EDIT) {
        v->favorites_edit=!v->favorites_edit;
        v->favorite_selection=0;
    } else if(action==FAV_SAVE || action==FAV_SAVE_PLAYING) save_favorite(v,action==FAV_SAVE_PLAYING);
    else if(editable(v,PERSONAL_FAVORITES)) {
        if((action==FAV_UP || action==FAV_DOWN) && app_runtime_favorite_move(v->application,v->radio_tab,index,action==FAV_UP?-1:1)) {
            v->favorite_selection=action==FAV_UP?index-1:index+1;
            v->favorite_scroll=(int32_t)v->favorite_selection*52;
            if(v->favorite_list)
                lv_obj_scroll_to_y(v->favorite_list,v->favorite_scroll,LV_ANIM_OFF);
            v->favorite_notice=NULL;
            edited(v,PERSONAL_FAVORITES);
        }
        if(action==FAV_REMOVE && app_runtime_favorite_remove(v->application,v->radio_tab,index)) {
            edited(v,PERSONAL_FAVORITES);
            v->favorite_selection=index<list->count?index:list->count?list->count-1:0;
            v->favorite_notice=NULL;
        }
    }
}

static void action_event(lv_event_t *event)
{
    lv_obj_t *target=lv_event_get_target_obj(event);
    radio_view_t *v=lv_obj_get_user_data(lv_obj_get_screen(target));
    int action=(int)(intptr_t)lv_event_get_user_data(event);
    if((action>=PRESET_EDIT && action<=PRESET_REMOVE) || action>=PRESET_ROW) preset_action(v,action);
    else favorite_action(v,action);
    v->dirty=true;
}

static lv_obj_t *button(lv_obj_t *parent,const char *label,int x,int y,int w,int h,
                        int action,bool enabled,bool selected)
{
    lv_obj_t *result=ui_button(parent,label,x,y,w,h,selected,action_event,action);
    lv_obj_set_style_text_font(lv_obj_get_child(result,0),&radio_font_18,0);
    if(!enabled) {
        lv_obj_add_state(result,LV_STATE_DISABLED);
        lv_obj_set_style_opa(result,LV_OPA_50,LV_STATE_DISABLED);
    }
    return result;
}

static lv_obj_t *list_panel(lv_obj_t *body,int x,int y,int width,int height)
{
    lv_obj_t *list=ui_panel(body,x,y,width,height,UI_PAPER);
    lv_obj_add_flag(list,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(list,LV_DIR_VER);
    return list;
}

static void row(lv_obj_t *list,const char *name,int y,int width,int action,bool enabled,bool selected)
{
    lv_obj_t *b=button(list,name,0,y,width,48,action,enabled,selected);
    lv_obj_t *label=lv_obj_get_child(b,0);
    lv_label_set_long_mode(label,LV_LABEL_LONG_DOT);
    lv_obj_set_height(label,lv_font_get_line_height(&radio_font_18));
    lv_obj_set_width(label,width-20);
    lv_obj_center(label);
}

void personal_favorite_controls(radio_view_t *v,lv_obj_t *body)
{
    bool web=v->radio_tab==RADIO_WEB;
    int y=web?54:0;
    favorite_t entry;
    button(body,"Preferiti",web?784:456,y,web?184:158,46,FAV_OPEN,true,false);
    button(body,"Salva selezione",web?596:624,web?234:0,174,46,FAV_SAVE,
           editable(v,PERSONAL_FAVORITES) && capture(v,false,&entry),false);
    button(body,"Salva in ascolto",web?782:812,web?234:0,180,46,FAV_SAVE_PLAYING,
           editable(v,PERSONAL_FAVORITES) && capture(v,true,&entry),false);
    if(web) ui_text(body,save_message(v,PERSONAL_FAVORITES,v->favorite_notice),596,282,360,&radio_font_18,UI_MUTED);
    else ui_text(body,save_message(v,PERSONAL_FAVORITES,v->favorite_notice),455,49,520,&radio_font_18,UI_MUTED);
}

void personal_favorites_render(radio_view_t *v,lv_obj_t *body)
{
    const favorite_list_t *list=&v->personal.favorites[v->radio_tab];
    button(body,"Catalogo",456,0,180,48,FAV_CLOSE,true,false);
    button(body,v->favorites_edit?"Fine":"Modifica",648,0,180,48,FAV_EDIT,list->count>0,v->favorites_edit);
    v->favorite_list=list_panel(body,0,65,976,v->favorites_edit?205:257);
    if(!list->count) ui_text(v->favorite_list,"Nessun preferito",12,12,900,&radio_font_21,UI_MUTED);
    favorite_catalog_t available=catalogs(v);
    for(unsigned i=0;i<list->count;++i) {
        unsigned item;
        const char *name;
        favorite_availability_t state=favorite_resolve(available,v->radio_tab,&list->entries[i],&item,&name);
        char label[320];
        snprintf(label,sizeof(label),"%s%s",name,state==FAVORITE_DAB_UNVERIFIED?
            "  ·  Rileggi servizi DAB":state==FAVORITE_MISSING?"  ·  Non disponibile":"");
        row(v->favorite_list,label,(int)i*52,950,FAV_ROW+(int)i,
            v->favorites_edit || state==FAVORITE_AVAILABLE,v->favorites_edit && i==v->favorite_selection);
    }
    lv_obj_scroll_to_y(v->favorite_list,v->favorite_scroll,LV_ANIM_OFF);
    if(v->favorites_edit) {
        unsigned i=v->favorite_selection;
        bool edit=editable(v,PERSONAL_FAVORITES) && i<list->count;
        button(body,"Sposta su",0,277,170,48,FAV_UP,edit && i>0,false);
        button(body,"Sposta giù",180,277,170,48,FAV_DOWN,edit && i+1<list->count,false);
        button(body,"Rimuovi",360,277,170,48,FAV_REMOVE,edit,false);
    }
    ui_text(body,save_message(v,PERSONAL_FAVORITES,v->favorite_notice),0,330,976,&radio_font_18,UI_MUTED);
}

void personal_presets_render(radio_view_t *v,lv_obj_t *body)
{
    const eq_preset_list_t *list=&v->personal.presets;
    bool edit=editable(v,PERSONAL_PRESETS);
    ui_text(body,"Preset",516,59,220,&radio_font_21,UI_INK);
    button(body,v->presets_edit?"Fine":"Modifica",805,50,165,44,PRESET_EDIT,list->count>0,v->presets_edit);
    v->preset_list=list_panel(body,516,103,454,158);
    if(!list->count) ui_text(v->preset_list,"Nessun preset",10,8,425,&radio_font_18,UI_MUTED);
    for(unsigned i=0;i<list->count;++i)
        row(v->preset_list,list->entries[i].name,(int)i*52,430,PRESET_ROW+(int)i,true,
            v->presets_edit && i==v->preset_selection);
    lv_obj_scroll_to_y(v->preset_list,v->preset_scroll,LV_ANIM_OFF);
    if(v->presets_edit) {
        bool selected=edit && v->preset_selection<list->count;
        button(body,"Sostituisci",516,267,220,46,PRESET_REPLACE,selected,false);
        button(body,"Rimuovi",744,267,226,46,PRESET_REMOVE,selected,false);
    } else button(body,"Salva nuovo preset",516,267,454,46,PRESET_NEW,edit,false);
    ui_text(body,save_message(v,PERSONAL_PRESETS,v->preset_notice),516,324,454,&radio_font_18,UI_MUTED);
}
