#define _GNU_SOURCE
#include "src/platform/tuner/dab_catalog.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool number(const char *s,unsigned *value)
{
    if(!*s) return false;
    char *end; unsigned long parsed=strtoul(s,&end,10);
    if(*end || parsed>1000000) return false;
    *value=(unsigned)parsed; return true;
}
bool dab_catalog_load(dab_catalog_t *catalog,const char *path)
{
    memset(catalog,0,sizeof(*catalog));
    if(!path) return false;
    FILE *f=fopen(path,"r");
    if(!f) return false;
    bool ok=true;
    char line[512];
    while(fgets(line,sizeof(line),f)) {
        if(catalog->count==DAB_CATALOG_CAPACITY || !strchr(line,'\n')) { ok=false; break; }
        line[strcspn(line,"\n")]=0;
        char *field[4]={line};
        for(unsigned i=1;i<4;++i) {
            field[i]=strchr(field[i-1],'\t');
            if(!field[i]) { ok=false; break; }
            *field[i]++=0;
        }
        if(!ok || strchr(field[3],'\t')) { ok=false; break; }
        unsigned index,khz;
        if(!number(field[0],&index) || index!=catalog->count ||
           !number(field[3],&khz) || (khz && (khz<174000 || khz>240000)) ||
           !*field[1] || strlen(field[1])>=sizeof(catalog->titles[0]) ||
           strlen(field[2])>=sizeof(catalog->details[0])-24) { ok=false; break; }
        unsigned n=catalog->count++;
        snprintf(catalog->titles[n],sizeof(catalog->titles[n]),"%s",field[1]);
        if(khz) snprintf(catalog->details[n],sizeof(catalog->details[n]),
                         "%s%s%u,%03u MHz",field[2],*field[2]?" - ":"",khz/1000,khz%1000);
        else snprintf(catalog->details[n],sizeof(catalog->details[n]),
                      "%s%sfrequenza da verificare",field[2],*field[2]?" - ":"");
        catalog->items[n]=(radio_item_t){catalog->titles[n],catalog->details[n],khz};
    }
    if(ferror(f)) ok=false;
    if(fclose(f)) ok=false;
    if(!ok || !catalog->count) { memset(catalog,0,sizeof(*catalog)); return false; }
    return true;
}

bool dab_catalog_from_cache(dab_catalog_t *catalog,const station_cache_t *cache)
{
    if(!catalog || !cache || cache->kind!=STATION_DAB ||
       cache->count>DAB_CATALOG_CAPACITY) return false;
    dab_catalog_t next={0};
    for(unsigned i=0;i<cache->count;i++) {
        const station_entry_t *entry=&cache->entries[i];
        unsigned char any=0;
        for(unsigned j=0;j<sizeof(entry->service_hash);j++) any|=entry->service_hash[j];
        if(entry->key!=i || !entry->name[0] || !any ||
           strnlen(entry->name,sizeof(entry->name))==sizeof(entry->name) ||
           strnlen(entry->ensemble,sizeof(entry->ensemble))==sizeof(entry->ensemble))
            return false;
        snprintf(next.titles[i],sizeof(next.titles[i]),"%s",entry->name);
        snprintf(next.details[i],sizeof(next.details[i]),"%s",
                 entry->ensemble[0]?entry->ensemble:"Identita da verificare sul T4B");
        next.items[i]=(radio_item_t){next.titles[i],next.details[i],0};
        next.count=i+1;
    }
    *catalog=next;
    for(unsigned i=0;i<catalog->count;i++) {
        catalog->items[i].title=catalog->titles[i];
        catalog->items[i].detail=catalog->details[i];
    }
    return true;
}
