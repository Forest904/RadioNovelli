#include "src/ui/screens/personal.h"
#include "src/ui/theme/theme.h"
#include <stdio.h>
#include <string.h>

enum { PRESET_EDIT=1,PRESET_NEW,PRESET_REPLACE,PRESET_REMOVE,PRESET_ROW=32 };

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
