#include "src/core/preferences/personal.h"
#include "src/core/player/fm_request.h"
#include "src/core/system/form.h"
#include <string.h>

static bool valid_text(const char *text,size_t size)
{
    size_t len=0;
    while(len<size && text[len]) ++len;
    if(!len || len==size) return false;
    for(size_t i=0;i<len;++i)
        if((unsigned char)text[i]<32 || (unsigned char)text[i]==127) return false;
    return true;
}

bool favorite_valid(radio_source_t source,const favorite_t *entry)
{
    static const uint8_t empty[DAB_FINGERPRINT_SIZE];
    if(!valid_text(entry->label,sizeof(entry->label))) return false;
    switch(source) {
    case RADIO_FM: return fm_frequency_valid(entry->khz);
    case RADIO_DAB: return memcmp(entry->dab,empty,sizeof(empty))!=0;
    case RADIO_WEB: return valid_text(entry->web,sizeof(entry->web));
    default: return false;
    }
}

personal_add_t favorite_add(favorite_list_t *list,radio_source_t source,const favorite_t *entry)
{
    if(!favorite_valid(source,entry)) return PERSONAL_INVALID;
    for(unsigned i=0;i<list->count;++i) {
        const favorite_t *old=&list->entries[i];
        if((source==RADIO_FM && old->khz==entry->khz) ||
           (source==RADIO_DAB && !memcmp(old->dab,entry->dab,sizeof(entry->dab))) ||
           (source==RADIO_WEB && !strcmp(old->web,entry->web))) return PERSONAL_DUPLICATE;
    }
    if(list->count>=FAVORITES_MAX) return PERSONAL_FULL;
    list->entries[list->count++]=*entry;
    return PERSONAL_ADDED;
}

bool favorite_move(favorite_list_t *list,unsigned index,int direction)
{
    if(index>=list->count || (direction!=1 && direction!=-1)) return false;
    int target=(int)index+direction;
    if(target<0 || (unsigned)target>=list->count) return false;
    favorite_t saved=list->entries[target];
    list->entries[target]=list->entries[index];
    list->entries[index]=saved;
    return true;
}

bool favorite_remove(favorite_list_t *list,unsigned index)
{
    if(index>=list->count) return false;
    --list->count;
    memmove(&list->entries[index],&list->entries[index+1],
            (list->count-index)*sizeof(list->entries[0]));
    return true;
}

bool eq_preset_valid(const eq_preset_t *preset)
{
    if(!valid_text(preset->name,sizeof(preset->name)) ||
       form_validate(FORM_NAME,preset->name)!=FORM_VALID) return false;
    for(unsigned i=0;i<EQ_OUTPUT_COUNT;++i)
        for(unsigned j=0;j<EQ_BANDS;++j)
            if(preset->curve[i].db[j]<-EQ_GAIN_LIMIT_DB || preset->curve[i].db[j]>EQ_GAIN_LIMIT_DB) return false;
    return true;
}

personal_add_t eq_preset_add(eq_preset_list_t *list,const eq_preset_t *preset)
{
    if(!eq_preset_valid(preset)) return PERSONAL_INVALID;
    for(unsigned i=0;i<list->count;++i)
        if(!strcmp(list->entries[i].name,preset->name)) return PERSONAL_DUPLICATE;
    if(list->count>=EQ_PRESETS_MAX) return PERSONAL_FULL;
    list->entries[list->count++]=*preset;
    return PERSONAL_ADDED;
}

bool eq_preset_remove(eq_preset_list_t *list,unsigned index)
{
    if(index>=list->count) return false;
    --list->count;
    memmove(&list->entries[index],&list->entries[index+1],
            (list->count-index)*sizeof(list->entries[0]));
    return true;
}

void eq_preset_apply(eq_preferences_t *preferences,const eq_preset_t *preset)
{
    memcpy(preferences->curve,preset->curve,sizeof(preferences->curve));
}
