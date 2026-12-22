#define _GNU_SOURCE
#include "src/services/connected/connected_catalog.h"
#include <arpa/inet.h>
#include <cJSON.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

enum { MAX_ASSETS=1024, MAX_SNAPSHOT=4000000, MAX_IMAGE=524288, MAX_TOTAL=16000000 };
typedef struct {
    char hash[65];
    connected_thumbnail_t blob;
} asset_t;
struct connected_catalog {
    asset_t *assets;
    unsigned count;
    size_t total;
    cJSON *fm,*web;
    web_catalog_t stations;
};
static const char *str(const cJSON *obj,const char *key)
{ return cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(obj,key)); }
static cJSON *rows(const cJSON *obj)
{ return cJSON_GetObjectItemCaseSensitive(obj,"stations"); }
static asset_t *find(const connected_catalog_t *c,const char *hash)
{
    if(!hash) return NULL;
    for(unsigned i=0;i<c->count;++i) if(!strcmp(c->assets[i].hash,hash)) return &c->assets[i];
    return NULL;
}
static connected_catalog_t *create(void)
{
    connected_catalog_t *c=calloc(1,sizeof(*c));
    if(c && !(c->assets=calloc(MAX_ASSETS,sizeof(*c->assets)))) { free(c); return NULL; }
    return c;
}
void connected_catalog_free(connected_catalog_t *c)
{
    if(!c) return;
    for(unsigned i=0;i<c->count;++i) free((void *)c->assets[i].blob.png);
    free(c->assets); cJSON_Delete(c->fm); cJSON_Delete(c->web); web_catalog_close(&c->stations); free(c);
}
web_catalog_t *connected_catalog_web(connected_catalog_t *c) { return c?&c->stations:NULL; }
static bool get(connected_catalog_t *c,const connected_config_t *cfg,const connected_artifact_t *a,
                size_t limit,const atomic_bool *cancel)
{
    if(c->count>=MAX_ASSETS || a->size>MAX_TOTAL-c->total) return false;
    connected_reply_t reply={0};
    if(!connected_artifact(cfg,a,limit,cancel,&reply)) { connected_reply_close(&reply); return false; }
    asset_t *asset=&c->assets[c->count++];
    strcpy(asset->hash,a->hash); asset->blob.png=reply.data; asset->blob.bytes=reply.size;
    c->total+=reply.size; return true;
}
static bool snapshot(asset_t *a,const char *kind,cJSON **out)
{
    const char *end=NULL;
    if(!a->blob.bytes || a->blob.bytes>MAX_SNAPSHOT || memchr(a->blob.png,0,a->blob.bytes)) return false;
    *out=cJSON_ParseWithLengthOpts((const char *)a->blob.png,a->blob.bytes,&end,0);
    cJSON *schema=cJSON_GetObjectItemCaseSensitive(*out,"schema");
    const char *k=str(*out,"kind");
    return end==(const char *)a->blob.png+a->blob.bytes && k && !strcmp(k,kind) &&
           cJSON_IsNumber(schema) && schema->valuedouble==1 && cJSON_IsArray(rows(*out)) &&
           cJSON_GetArraySize(rows(*out))<=WEB_MAX_STATIONS;
}
static uint32_t be32(const unsigned char *p)
{ uint32_t n; memcpy(&n,p,4); return ntohl(n); }
static bool logo(connected_catalog_t *c,const cJSON *row,const connected_config_t *cfg,const atomic_bool *cancel)
{
    const cJSON *ref=cJSON_GetObjectItemCaseSensitive(row,"logo");
    if(!ref) return true;
    connected_artifact_t desc;
    if(!connected_descriptor(ref,&desc) || desc.size>MAX_IMAGE) return false;
    asset_t *asset=find(c,desc.hash);
    if(!asset && cfg && get(c,cfg,&desc,MAX_IMAGE,cancel)) asset=&c->assets[c->count-1];
    if(!asset || asset->blob.bytes!=desc.size || desc.size<33) return false;
    const unsigned char *p=asset->blob.png;
    if(memcmp(p,"\x89PNG\r\n\x1a\n",8) || be32(p+8)!=13 || memcmp(p+12,"IHDR",4)) return false;
    asset->blob.width=be32(p+16); asset->blob.height=be32(p+20);
    return asset->blob.width && asset->blob.height && asset->blob.width<=512 && asset->blob.height<=512;
}
static bool cell(const char *s,size_t cap)
{ return s && strlen(s)<=cap && !strpbrk(s,"\t\r\n"); }
static bool prepare(connected_catalog_t *c,const connected_config_t *cfg,const atomic_bool *cancel)
{
    if(c->count<2 || !snapshot(&c->assets[0],"fm",&c->fm) || !snapshot(&c->assets[1],"web",&c->web)) return false;
    const cJSON *row;
    cJSON_ArrayForEach(row,rows(c->fm)) {
        const cJSON *names=cJSON_GetObjectItemCaseSensitive(row,"match_names"),*alias;
        if(!cell(str(row,"id"),80) || !cell(str(row,"name"),256) || !cJSON_IsArray(names) ||
           !cJSON_IsArray(cJSON_GetObjectItemCaseSensitive(row,"frequencies_khz")) || !logo(c,row,cfg,cancel)) return false;
        cJSON_ArrayForEach(alias,names) if(!cJSON_IsString(alias)) return false;
    }
    char *tsv=NULL; size_t n=0;
    FILE *out=open_memstream(&tsv,&n);
    if(!out) return false;
    bool ok=fputs("RADIO4G-WEB-1\n",out)>=0;
    cJSON_ArrayForEach(row,rows(c->web)) {
        const cJSON *stream=cJSON_GetArrayItem(cJSON_GetObjectItemCaseSensitive(row,"streams"),0);
        const char *id=str(row,"id"),*name=str(row,"name"),*region=str(row,"region"),*url=str(stream,"url"),*codec=str(stream,"codec");
        if(!cell(id,80) || !*id || !cell(name,256) || !*name || !cell(region,128) || !cell(url,2048) ||
           !cell(codec,32) || !logo(c,row,cfg,cancel) || fprintf(out,"%s\t%s\t%s\t%s\t%s\t0\t%d\n",
               id,name,url,region,codec,!strcasecmp(region,"Roma"))<0) { ok=false; break; }
    }
    if(fclose(out)) ok=false;
    if(ok) {
        web_catalog_parse(&c->stations,(const unsigned char *)tsv,n);
        ok=(c->stations.status==WEB_READY || c->stations.status==WEB_EMPTY) && !c->stations.skipped;
    }
    free(tsv); return ok;
}
connected_catalog_t *connected_catalog_fetch(const connected_config_t *cfg,const connected_offer_t *offer,const atomic_bool *cancel)
{
    connected_catalog_t *c=create();
    if(c && get(c,cfg,&offer->fm,MAX_SNAPSHOT,cancel) && get(c,cfg,&offer->web,MAX_SNAPSHOT,cancel) &&
       prepare(c,cfg,cancel)) return c;
    connected_catalog_free(c); return NULL;
}
static const connected_thumbnail_t *image(const connected_catalog_t *c,const cJSON *row)
{
    asset_t *a=find(c,str(cJSON_GetObjectItemCaseSensitive(row,"logo"),"sha256"));
    return a?&a->blob:NULL;
}
const connected_thumbnail_t *connected_catalog_web_image(const connected_catalog_t *c,const char *id)
{
    if(!c || !id) return NULL;
    const cJSON *row;
    cJSON_ArrayForEach(row,rows(c->web)) if(!strcmp(str(row,"id"),id)) return image(c,row);
    return NULL;
}
/* RDS comparison follows the case-fold and whitespace table used by the publisher. */
extern bool connected_name_equal(const char *,const char *);
const connected_thumbnail_t *connected_catalog_fm(const connected_catalog_t *c,const char *name,
                                                 unsigned pi,unsigned frequency,const char *region)
{
    if(!c || !name || !*name) return NULL;
    const cJSON *row,*matched=NULL;
    char pi_text[8]; snprintf(pi_text,sizeof(pi_text),"%04X",pi);
    cJSON_ArrayForEach(row,rows(c->fm)) {
        const cJSON *alias;
        bool named=false;
        cJSON_ArrayForEach(alias,cJSON_GetObjectItemCaseSensitive(row,"match_names"))
            if(connected_name_equal(name,alias->valuestring)) { named=true; break; }
        if(!named) continue;
        const char *p=str(row,"pi"),*area=str(row,"region");
        if(pi && p && *p && strcasecmp(p,pi_text)) continue;
        if(region && *region && area && *area && !connected_name_equal(region,area)) continue;
        const cJSON *freqs=cJSON_GetObjectItemCaseSensitive(row,"frequencies_khz"),*f;
        if(frequency && cJSON_GetArraySize(freqs)) {
            bool tuned=false;
            cJSON_ArrayForEach(f,freqs) if(cJSON_IsNumber(f) && f->valuedouble==frequency) tuned=true;
            if(!tuned) continue;
        }
        if(matched) return NULL;
        matched=row;
    }
    return matched?image(c,matched):NULL;
}
static bool transfer(int fd,void *buf,size_t bytes,bool writing)
{
    unsigned char *p=buf;
    while(bytes) {
        ssize_t n=writing?write(fd,p,bytes):read(fd,p,bytes);
        if(n<0 && errno==EINTR) continue;
        if(n<=0) return false;
        bytes-=(size_t)n; p+=n;
    }
    return true;
}
bool connected_catalog_write(const connected_catalog_t *c,int fd)
{
    uint32_t header[]={htonl(0x52344331),htonl(c->count)};
    if(!transfer(fd,header,sizeof(header),true)) return false;
    for(unsigned i=0;i<c->count;++i) {
        asset_t *a=&c->assets[i];
        uint32_t n=htonl((uint32_t)a->blob.bytes);
        if(!transfer(fd,&n,4,true) || !transfer(fd,a->hash,64,true) ||
           !transfer(fd,(void *)a->blob.png,a->blob.bytes,true)) return false;
    }
    return true;
}
connected_catalog_t *connected_catalog_read(int fd)
{
    uint32_t h[2];
    if(!transfer(fd,h,sizeof(h),false) || ntohl(h[0])!=0x52344331 || ntohl(h[1])>MAX_ASSETS) return NULL;
    connected_catalog_t *c=create();
    if(!c) return NULL;
    for(unsigned i=0;i<ntohl(h[1]);++i) {
        uint32_t n;
        asset_t *a=&c->assets[c->count++];
        if(!transfer(fd,&n,4,false) || !transfer(fd,a->hash,64,false)) goto invalid;
        size_t bytes=ntohl(n);
        if(!bytes || bytes>(i<2?MAX_SNAPSHOT:MAX_IMAGE) || bytes>MAX_TOTAL-c->total) goto invalid;
        unsigned char *data=malloc(bytes+1);
        if(!data) goto invalid;
        a->blob.png=data; a->blob.bytes=bytes; c->total+=bytes; data[bytes]=0;
        if(!transfer(fd,data,bytes,false) || !connected_bytes_match(data,bytes,a->hash)) goto invalid;
    }
    char extra;
    if(read(fd,&extra,1)==0 && prepare(c,NULL,NULL)) return c;
invalid:
    connected_catalog_free(c); return NULL;
}
