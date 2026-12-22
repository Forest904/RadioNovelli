#include "src/application/runtime/internal.h"

void app_runtime_preferences_restore(app_runtime_t *r,radio_preferences_t preferences)
{ r->preferences=preferences; }
radio_preferences_t app_runtime_preferences_snapshot(const app_runtime_t *r)
{
    radio_preferences_t snapshot=r->preferences;
    snapshot.volume=r->controls->volume;
    return snapshot;
}
void app_runtime_preferences_navigation(app_runtime_t *r,unsigned page,unsigned radio_tab,
                                       unsigned music_tab,unsigned focus_fm,unsigned frequency)
{
    r->preferences.page=page;
    r->preferences.radio_tab=radio_tab;
    r->preferences.music_tab=music_tab;
    r->preferences.focus_fm=focus_fm;
    r->preferences.last_fm_khz=frequency;
}
personal_t app_runtime_personal_snapshot(const app_runtime_t *r)
{ return r->personal; }
static bool personal_editable(const app_runtime_t *r,personal_record_t kind)
{
    return !r->personal.busy && r->personal.status[kind]!=PERSONAL_READONLY &&
        r->personal.status[kind]!=PERSONAL_FAILED;
}
static void personal_edited(app_runtime_t *r,personal_record_t kind)
{
    r->personal.status[kind]=r->personal_persistent?PERSONAL_PENDING:PERSONAL_SAVED;
    r->personal.busy=r->personal_persistent;
}
personal_add_t app_runtime_favorite_add(app_runtime_t *r,radio_source_t source,const favorite_t *entry)
{
    if(source>RADIO_WEB || !personal_editable(r,PERSONAL_FAVORITES)) return PERSONAL_INVALID;
    personal_add_t result=favorite_add(&r->personal.favorites[source],source,entry);
    if(result==PERSONAL_ADDED) personal_edited(r,PERSONAL_FAVORITES);
    return result;
}
bool app_runtime_favorite_move(app_runtime_t *r,radio_source_t source,unsigned index,int direction)
{
    if(source>RADIO_WEB || !personal_editable(r,PERSONAL_FAVORITES) ||
       !favorite_move(&r->personal.favorites[source],index,direction)) return false;
    personal_edited(r,PERSONAL_FAVORITES); return true;
}
bool app_runtime_favorite_remove(app_runtime_t *r,radio_source_t source,unsigned index)
{
    if(source>RADIO_WEB || !personal_editable(r,PERSONAL_FAVORITES) ||
       !favorite_remove(&r->personal.favorites[source],index)) return false;
    personal_edited(r,PERSONAL_FAVORITES); return true;
}
personal_add_t app_runtime_preset_add(app_runtime_t *r,const eq_preset_t *preset)
{
    if(!personal_editable(r,PERSONAL_PRESETS)) return PERSONAL_INVALID;
    personal_add_t result=eq_preset_add(&r->personal.presets,preset);
    if(result==PERSONAL_ADDED) personal_edited(r,PERSONAL_PRESETS);
    return result;
}
bool app_runtime_preset_replace(app_runtime_t *r,unsigned index)
{
    if(!personal_editable(r,PERSONAL_PRESETS) || index>=r->personal.presets.count) return false;
    memcpy(r->personal.presets.entries[index].curve,r->preferences.eq.curve,sizeof(r->preferences.eq.curve));
    personal_edited(r,PERSONAL_PRESETS); return true;
}
bool app_runtime_preset_remove(app_runtime_t *r,unsigned index)
{
    if(!personal_editable(r,PERSONAL_PRESETS) || !eq_preset_remove(&r->personal.presets,index)) return false;
    personal_edited(r,PERSONAL_PRESETS); return true;
}
bool app_runtime_preset_apply(app_runtime_t *r,unsigned index)
{
    if(index>=r->personal.presets.count) return false;
    eq_preferences_t eq=r->preferences.eq;
    eq_preset_apply(&eq,&r->personal.presets.entries[index]);
    app_runtime_equalizer(r,eq); return true;
}
