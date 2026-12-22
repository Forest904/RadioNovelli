#include "src/services/catalogs/web_catalog.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#define WEB_MAX_BYTES 4000000
extern const unsigned char web_catalog_embedded[];
extern const unsigned long web_catalog_embedded_size;
static bool text_valid(const unsigned char *p,size_t size)
{
    for(size_t i=0;i<size;) {
        unsigned ch=p[i++],left=0,min=0;
        if(ch<128) {
            if((ch<32 && ch!='\n' && ch!='\t') || ch==127) return false;
            continue;
        }
        if(ch>=0xc2 && ch<=0xdf) { left=1; min=0x80; ch&=0x1f; }
        else if(ch>=0xe0 && ch<=0xef) { left=2; min=0x800; ch&=0xf; }
        else if(ch>=0xf0 && ch<=0xf4) { left=3; min=0x10000; ch&=7; }
        else return false;
        if(size-i<left) return false;
        while(left--) {
            if((p[i]&0xc0)!=0x80) return false;
            ch=(ch<<6)|(p[i++]&0x3f);
        }
        if(ch<min || ch>0x10ffff || (ch>=0xd800 && ch<=0xdfff)) return false;
    }
    return true;
}

void web_catalog_close(web_catalog_t *c)
{
    free(c->storage); free(c->stations);
    memset(c,0,sizeof(*c)); c->status=WEB_ABSENT;
}
static bool url_valid(const char *s)
{
    const char *host=NULL;
    if(!strncmp(s,"http://",7)) host=s+7;
    if(!strncmp(s,"https://",8)) host=s+8;
    if(!host || !*host || *host=='/' || strlen(s)>2048) return false;
    for(const unsigned char *p=(const unsigned char *)s;*p;++p)
        if(*p<=32 || *p==127 || *p=='@' || *p=='\\') return false;
    return true;
}
void web_catalog_parse(web_catalog_t *c,const unsigned char *data,size_t size)
{
    memset(c,0,sizeof(*c)); c->status=WEB_ABSENT;
    if(!data || !size) return;
    c->status=WEB_INVALID;
    const char header[]="RADIO4G-WEB-1\n";
    if(size>WEB_MAX_BYTES || size<sizeof(header)-1 ||
       memcmp(data,header,sizeof(header)-1) || data[size-1]!='\n' || !text_valid(data,size)) return;
    c->storage=malloc(size+1);
    c->stations=calloc(WEB_MAX_STATIONS,sizeof(*c->stations));
    if(!c->storage || !c->stations) goto invalid;
    memcpy(c->storage,data,size); c->storage[size]=0;
    char *line=c->storage+sizeof(header)-1;
    unsigned rows=0;
    while(*line) {
        if(++rows>WEB_MAX_STATIONS) goto invalid;
        char *end=strchr(line,'\n');
        if(!end) goto invalid;
        *end=0;
        char *f[7]={line};
        for(unsigned i=1;i<7;++i) {
            char *tab=strchr(f[i-1],'\t');
            if(!tab) goto invalid;
            *tab=0; f[i]=tab+1;
        }
        if(strchr(f[6],'\t')) goto invalid;
        bool valid=*f[0] && strlen(f[0])<=80 && *f[1] && strlen(f[1])<=256 &&
            url_valid(f[2]) && strlen(f[3])<=128 && strlen(f[4])<=32 &&
            (!strcmp(f[5],"0") || !strcmp(f[5],"1")) &&
            (!strcmp(f[6],"0") || !strcmp(f[6],"1"));
        for(unsigned j=0;valid && j<c->count;++j)
            if(!strcmp(c->stations[j].id,f[0]) || !strcmp(c->stations[j].url,f[2])) valid=false;
        if(valid) {
            c->stations[c->count++]=(web_station_t){f[0],f[1],f[2],f[3],f[4],*f[5]=='1',*f[6]=='1'};
            if(*f[6]=='1') ++c->roma_count;
        } else ++c->skipped;
        line=end+1;
    }
    c->status=c->count?WEB_READY:WEB_EMPTY;
    return;
invalid:
    web_catalog_close(c); c->status=WEB_INVALID;
}
void web_catalog_open(web_catalog_t *c,const char *path)
{
    if(!path) { web_catalog_parse(c,web_catalog_embedded,web_catalog_embedded_size); return; }
    memset(c,0,sizeof(*c)); c->status=WEB_ABSENT;
    struct stat info;
    if(stat(path,&info)) return;
    if(!S_ISREG(info.st_mode) || info.st_size>WEB_MAX_BYTES) { c->status=WEB_INVALID; return; }
    FILE *f=fopen(path,"rb");
    if(!f) return;
    unsigned char *data=malloc(WEB_MAX_BYTES+1);
    if(!data) { fclose(f); c->status=WEB_INVALID; return; }
    size_t size=fread(data,1,WEB_MAX_BYTES+1,f);
    bool error=ferror(f); fclose(f);
    if(error) c->status=WEB_INVALID;
    else web_catalog_parse(c,data,size);
    free(data);
}
unsigned web_catalog_count(const web_catalog_t *c,bool roma) { return roma?c->roma_count:c->count; }
const web_station_t *web_catalog_at(const web_catalog_t *c,bool roma,unsigned index)
{
    if(!roma) return index<c->count?&c->stations[index]:NULL;
    for(unsigned i=0;i<c->count;++i) if(c->stations[i].roma && index--==0) return &c->stations[i];
    return NULL;
}
bool web_catalog_select(web_catalog_t *c,bool roma,unsigned index)
{
    const web_station_t *s=web_catalog_at(c,roma,index);
    if(!s) return false;
    c->selected=(unsigned)(s-c->stations); c->has_selection=true;
    printf("WEB_SELECTED id=%s directory_ok=%u device_verified=0 playback=not_requested\n",s->id,s->directory_ok);
    return true;
}
