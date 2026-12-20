#include "platform/personal_store.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const names[]={"favorites.v1","eq-presets.v1"};
enum {
    FM_WIDTH=4, DAB_WIDTH=DAB_FINGERPRINT_SIZE, WEB_WIDTH=FAVORITE_ID_SIZE,
    FAVORITES_SIZE=3+FAVORITES_MAX*(FM_WIDTH+DAB_WIDTH+WEB_WIDTH+3*FAVORITE_LABEL_SIZE),
    PRESET_GAIN_BIAS=6, /* Keep existing v1 gain bytes; negative overflow uses 254–255. */
    PRESETS_SIZE=1+EQ_PRESETS_MAX*(EQ_PRESET_NAME_SIZE+EQ_OUTPUT_COUNT*EQ_BANDS)
};
static const unsigned key_width[]={FM_WIDTH,DAB_WIDTH,WEB_WIDTH};

static bool favorites_write(unsigned char *p,const personal_t *value)
{
    for(radio_source_t source=RADIO_FM;source<=RADIO_WEB;++source) {
        const favorite_list_t *list=&value->favorites[source];
        if(list->count>FAVORITES_MAX) return false;
        *p++=(unsigned char)list->count;
        for(unsigned i=0;i<list->count;++i) {
            const favorite_t *entry=&list->entries[i];
            if(!favorite_valid(source,entry)) return false;
            if(source==RADIO_FM)
                for(unsigned j=0;j<FM_WIDTH;++j) p[j]=(unsigned char)(entry->khz>>(8*j));
            else if(source==RADIO_DAB) memcpy(p,entry->dab,DAB_WIDTH);
            else memcpy(p,entry->web,strlen(entry->web)+1);
            p+=key_width[source];
            memcpy(p,entry->label,strlen(entry->label)+1);
            p+=FAVORITE_LABEL_SIZE;
        }
        p+=(FAVORITES_MAX-list->count)*(key_width[source]+FAVORITE_LABEL_SIZE);
    }
    return true;
}

static bool favorites_read(const unsigned char *p,personal_t *value)
{
    for(radio_source_t source=RADIO_FM;source<=RADIO_WEB;++source) {
        unsigned count=*p++;
        favorite_list_t *list=&value->favorites[source];
        if(count>FAVORITES_MAX) return false;
        for(unsigned i=0;i<count;++i) {
            favorite_t entry={0};
            if(source==RADIO_FM)
                for(unsigned j=0;j<FM_WIDTH;++j) entry.khz|=(unsigned)p[j]<<(8*j);
            else if(source==RADIO_DAB) memcpy(entry.dab,p,DAB_WIDTH);
            else memcpy(entry.web,p,WEB_WIDTH);
            p+=key_width[source];
            memcpy(entry.label,p,FAVORITE_LABEL_SIZE);
            p+=FAVORITE_LABEL_SIZE;
            if(favorite_add(list,source,&entry)!=PERSONAL_ADDED) return false;
        }
        p+=(FAVORITES_MAX-count)*(key_width[source]+FAVORITE_LABEL_SIZE);
    }
    return true;
}

static bool presets_write(unsigned char *p,const eq_preset_list_t *list)
{
    if(list->count>EQ_PRESETS_MAX) return false;
    *p++=(unsigned char)list->count;
    for(unsigned i=0;i<list->count;++i) {
        const eq_preset_t *preset=&list->entries[i];
        if(!eq_preset_valid(preset)) return false;
        memcpy(p,preset->name,strlen(preset->name)+1);
        p+=EQ_PRESET_NAME_SIZE;
        for(unsigned j=0;j<EQ_OUTPUT_COUNT;++j)
            for(unsigned k=0;k<EQ_BANDS;++k) *p++=(unsigned char)(preset->curve[j].db[k]+PRESET_GAIN_BIAS);
    }
    return true;
}

static bool presets_read(const unsigned char *p,eq_preset_list_t *list)
{
    unsigned count=*p++;
    if(count>EQ_PRESETS_MAX) return false;
    for(unsigned i=0;i<count;++i) {
        eq_preset_t preset={0};
        memcpy(preset.name,p,EQ_PRESET_NAME_SIZE);
        p+=EQ_PRESET_NAME_SIZE;
        for(unsigned j=0;j<EQ_OUTPUT_COUNT;++j)
            for(unsigned k=0;k<EQ_BANDS;++k) {
                int encoded=*p++;
                int gain=(encoded>=254?encoded-256:encoded)-PRESET_GAIN_BIAS;
                if(gain < -EQ_GAIN_LIMIT_DB || gain > EQ_GAIN_LIMIT_DB) return false;
                preset.curve[j].db[k]=(int8_t)gain;
            }
        if(eq_preset_add(list,&preset)!=PERSONAL_ADDED) return false;
    }
    return true;
}

persist_read_status_t personal_store_load(const char *directory,personal_record_t kind,
                                          personal_t *value)
{
    if((unsigned)kind>=PERSONAL_RECORD_COUNT) return PERSIST_READ_IO;
    size_t size=kind==PERSONAL_FAVORITES?FAVORITES_SIZE:PRESETS_SIZE;
    unsigned char *data=malloc(size);
    personal_t *decoded=calloc(1,sizeof(*decoded));
    if(!data || !decoded) { free(data); free(decoded); return PERSIST_READ_IO; }
    char previous[40];
    snprintf(previous,sizeof(previous),"%s.previous",names[kind]);
    persist_read_status_t primary=PERSIST_READ_MISSING;
    for(unsigned i=0;i<2;++i) {
        persist_read_status_t status=persist_record_read(directory,i?previous:names[kind],data,size);
        if(status==PERSIST_READ_VALID) {
            memset(decoded,0,sizeof(*decoded));
            bool valid=kind==PERSONAL_FAVORITES?favorites_read(data,decoded):presets_read(data,&decoded->presets);
            if(valid) {
                if(kind==PERSONAL_FAVORITES) memcpy(value->favorites,decoded->favorites,sizeof(value->favorites));
                else value->presets=decoded->presets;
                primary=i?PERSIST_READ_PREVIOUS:PERSIST_READ_VALID;
                break;
            }
            status=PERSIST_READ_CORRUPT;
        }
        if(!i) {
            primary=status;
            if(status!=PERSIST_READ_CORRUPT && status!=PERSIST_READ_MISSING) break;
        } else if(primary==PERSIST_READ_MISSING) primary=status;
    }
    free(decoded);
    free(data);
    return primary;
}

bool personal_store_save(const char *directory,personal_record_t kind,const personal_t *value)
{
    if((unsigned)kind>=PERSONAL_RECORD_COUNT) return false;
    size_t size=kind==PERSONAL_FAVORITES?FAVORITES_SIZE:PRESETS_SIZE;
    unsigned char *data=calloc(1,size);
    if(!data) return false;
    bool valid=kind==PERSONAL_FAVORITES?favorites_write(data,value):presets_write(data,&value->presets);
    bool saved=valid && persist_record_write(directory,names[kind],data,size,true);
    free(data);
    return saved;
}
