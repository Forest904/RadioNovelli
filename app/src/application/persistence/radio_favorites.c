#include "src/application/persistence/radio_favorites.h"
#include "src/core/player/fm_request.h"
#include <stdio.h>
#include <string.h>

bool favorite_capture(favorite_catalog_t catalog,radio_source_t source,unsigned index,
                      unsigned tuned_khz,const char *rds_name,favorite_t *entry)
{
    *entry=(favorite_t){0};
    const radio_item_t *station=radio_catalog_item(catalog.radio,source,index);
    const char *label=station?station->title:NULL;
    switch(source) {
    case RADIO_FM:
        entry->khz=tuned_khz?tuned_khz:station?station->frequency_khz:0;
        if(rds_name && *rds_name) label=rds_name;
        if(!label && fm_frequency_valid(entry->khz)) {
            snprintf(entry->label,sizeof(entry->label),"%u,%02u MHz",entry->khz/1000,(entry->khz%1000)/10);
            label=entry->label;
        }
        break;
    case RADIO_DAB:
        if(!station || index>=catalog.dab_count) return false;
        memcpy(entry->dab,catalog.dab[index],sizeof(entry->dab));
        break;
    case RADIO_WEB:
        if(!catalog.web || index>=catalog.web->count) return false;
        snprintf(entry->web,sizeof(entry->web),"%s",catalog.web->stations[index].id);
        label=catalog.web->stations[index].name;
        break;
    default: return false;
    }
    if(label && label!=entry->label) snprintf(entry->label,sizeof(entry->label),"%s",label);
    return favorite_valid(source,entry);
}

favorite_availability_t favorite_resolve(favorite_catalog_t catalog,radio_source_t source,
                                         const favorite_t *entry,unsigned *item,const char **name)
{
    *name=entry->label;
    if(!favorite_valid(source,entry)) return FAVORITE_MISSING;
    switch(source) {
    case RADIO_FM:
        *item=fm_request(entry->khz,0);
        return FAVORITE_AVAILABLE;
    case RADIO_DAB:
        if(!catalog.dab_verified) return FAVORITE_DAB_UNVERIFIED;
        for(unsigned i=0;i<catalog.dab_count;++i) {
            if(memcmp(entry->dab,catalog.dab[i],sizeof(entry->dab))) continue;
            const radio_item_t *station=radio_catalog_item(catalog.radio,source,i);
            if(!station) break;
            *item=i;
            *name=station->title;
            return FAVORITE_AVAILABLE;
        }
        break;
    case RADIO_WEB:
        if(!catalog.web) break;
        for(unsigned i=0;i<catalog.web->count;++i) {
            if(strcmp(entry->web,catalog.web->stations[i].id)) continue;
            *item=i;
            *name=catalog.web->stations[i].name;
            return FAVORITE_AVAILABLE;
        }
        break;
    default: break;
    }
    return FAVORITE_MISSING;
}
