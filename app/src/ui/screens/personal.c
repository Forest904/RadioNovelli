#include "src/ui/screens/personal.h"
#include "src/ui/theme/theme.h"
#include "src/core/audio/presets.h"
#include <string.h>

enum { PRESET_EDIT=1,PRESET_TOGGLE,PRESET_REMOVE,PRESET_FACTORY=8,PRESET_ROW=32 };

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
    if(notice) return notice;
    if(v->personal.status[kind]==PERSONAL_PENDING) return "Salvataggio in corso…";
    if(v->personal.status[kind]==PERSONAL_FAILED) return "Salvataggio non confermato";
    if(v->personal.status[kind]==PERSONAL_READONLY) return "Dati in sola lettura";
    return v->personal.status[kind]==PERSONAL_SAVED?"Salvato":"";
}

static void preset_action(radio_view_t *v,int action)
{
    const eq_preset_list_t *list=&v->personal.presets;
    v->preset_notice=NULL;
    if(action==PRESET_TOGGLE) {
        v->legacy_presets=!v->legacy_presets;
        v->presets_edit=false;
        v->preset_scroll=0;
        v->preset_list=NULL;
    } else if(action==PRESET_EDIT) {
        v->presets_edit=!v->presets_edit;
        v->preset_selection=list->count;
    } else if(action==PRESET_REMOVE && editable(v,PERSONAL_PRESETS)) {
        if(app_runtime_preset_remove(v->application,v->preset_selection)) {
            edited(v,PERSONAL_PRESETS);
            v->presets_edit=false;
            if(!list->count) v->legacy_presets=false;
        } else v->preset_notice="Rimozione non riuscita";
    } else if(action>=PRESET_ROW && v->presets_edit) {
        v->preset_selection=(unsigned)(action-PRESET_ROW);
    } else {
        bool ok=action>=PRESET_ROW?
            app_runtime_preset_apply(v->application,(unsigned)(action-PRESET_ROW)):
            app_runtime_factory(v->application,(unsigned)(action-PRESET_FACTORY));
        if(!ok) v->preset_notice="Preset non disponibile";
        v->eq=app_runtime_preferences_snapshot(v->application).eq;
    }
}

static void action_event(lv_event_t *event)
{
    lv_obj_t *target=lv_event_get_target_obj(event);
    radio_view_t *v=lv_obj_get_user_data(lv_obj_get_screen(target));
    int action=(int)(intptr_t)lv_event_get_user_data(event);
    preset_action(v,action);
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

void personal_presets_render(radio_view_t *v,lv_obj_t *body)
{
    const eq_preset_list_t *list=&v->personal.presets;
    bool legacy=v->legacy_presets && list->count;
    eq_preset_id_t selected=eq_identify(&v->eq);
    ui_text(body,legacy?"I miei preset":"Preset",0,6,180,&radio_font_21,UI_INK);
    if(list->count) button(body,legacy?"Di fabbrica":"I miei preset",188,0,180,42,
                           PRESET_TOGGLE,true,false);
    v->preset_list=list_panel(body,0,50,368,legacy?226:270);
    for(unsigned i=0;i<(legacy?list->count:EQ_CUSTOM);i++)
        row(v->preset_list,legacy?list->entries[i].name:eq_factory(i)->name,(int)i*52,346,
            (legacy?PRESET_ROW:PRESET_FACTORY)+(int)i,true,
            legacy?v->presets_edit && i==v->preset_selection:selected==i);
    lv_obj_update_layout(v->preset_list);
    lv_obj_scroll_to_y(v->preset_list,v->preset_scroll,LV_ANIM_OFF);
    if(legacy) {
        bool edit=editable(v,PERSONAL_PRESETS);
        button(body,v->presets_edit?"Annulla":"Elimina…",0,280,160,40,PRESET_EDIT,edit,false);
        if(v->presets_edit)
            button(body,"Conferma",168,280,200,40,PRESET_REMOVE,
                   edit && v->preset_selection<list->count,false);
    }
    const char *notice=save_message(v,PERSONAL_PRESETS,v->preset_notice);
    ui_text(body,*notice?notice:"Preset per tutte le uscite",0,331,370,&radio_font_18,UI_MUTED);
}
