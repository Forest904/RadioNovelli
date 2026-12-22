#include "src/ui/screens/internal.h"

radio_source_t screen_explored(const radio_view_t *v)
{
    return v->page == PAGE_MUSIC ? v->music_tab : v->radio_tab;
}
const char *screen_item_name(const radio_view_t *v, radio_source_t source, unsigned index)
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
    if(source==RADIO_WEB && v->web && index<v->web->count) return v->web->stations[index].name;
    const radio_item_t *item=radio_catalog_item(v->catalog,source,index);
    return item ? item->title : "Elemento non disponibile";
}
