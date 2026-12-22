#define _GNU_SOURCE
#include "src/services/connected/web_directory_client.h"
#include <cJSON.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool directory_parameter(FILE *out,const char *key,const char *value)
{
    if(!value[0]) return true;
    if(fprintf(out,"&%s=",key)<0) return false;
    for(const unsigned char *p=(const unsigned char *)value;*p;++p)
        if(fprintf(out,"%%%02X",(unsigned)*p)<0) return false;
    return true;
}

static bool directory_text(const cJSON *object,const char *key,char *out,size_t cap)
{
    const char *value=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(object,key));
    if(!value || strlen(value)>=cap || strpbrk(value,"\r\n\t")) return false;
    strcpy(out,value);
    return true;
}

static void directory_logo(const connected_config_t *cfg,const atomic_bool *cancel,
                           const cJSON *row,const char *id,web_directory_page_t *page)
{
    connected_artifact_t ref;
    if(!connected_descriptor(cJSON_GetObjectItemCaseSensitive(row,"logo"),&ref) ||
       ref.size<33 || ref.size>sizeof(page->logo)) return;
    connected_reply_t image={0};
    if(connected_artifact(cfg,&ref,sizeof(page->logo),cancel,&image)) {
        const unsigned char *p=image.data;
        unsigned w=((unsigned)p[16]<<24)|((unsigned)p[17]<<16)|((unsigned)p[18]<<8)|p[19];
        unsigned h=((unsigned)p[20]<<24)|((unsigned)p[21]<<16)|((unsigned)p[22]<<8)|p[23];
        if(!memcmp(p,"\x89PNG\r\n\x1a\n",8) && !memcmp(p+12,"IHDR",4) &&
           w && w<=192 && h && h<=192) {
            strcpy(page->logo_station,id);
            memcpy(page->logo,p,image.size);
            page->logo_size=(unsigned)image.size;
            page->logo_width=w; page->logo_height=h;
        }
    }
    connected_reply_close(&image);
}

static bool directory_decode(const connected_reply_t *reply,web_directory_page_t *page,
                             const connected_config_t *cfg,const atomic_bool *cancel)
{
    cJSON *root=cJSON_ParseWithLength((const char *)reply->data,reply->size);
    const cJSON *rows=cJSON_GetObjectItemCaseSensitive(root,"stations");
    const cJSON *total=cJSON_GetObjectItemCaseSensitive(root,"count");
    const cJSON *cursor=cJSON_GetObjectItemCaseSensitive(root,"cursor");
    const char *status=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(root,"status"));
    bool ok=status && cJSON_IsArray(rows) && cJSON_IsNumber(total) && total->valueint>=0 &&
        cJSON_GetArraySize(rows)<=WEB_DIRECTORY_PAGE &&
        (cJSON_IsNull(cursor) || directory_text(root,"cursor",page->cursor,sizeof(page->cursor)));
    if(ok) {
        static const char *const keys[WEB_DIRECTORY_FACETS]={"country","region","city","genre","language","codec"};
        const cJSON *facets=cJSON_GetObjectItemCaseSensitive(root,"facets");
        for(unsigned i=0;i<WEB_DIRECTORY_FACETS;++i) {
            const cJSON *value;
            const cJSON *items=cJSON_GetObjectItemCaseSensitive(facets,keys[i]);
            cJSON_ArrayForEach(value,items) {
                unsigned n=page->facet_count[i];
                if(n==WEB_DIRECTORY_VALUES) break;
                web_directory_facet_t *facet=&page->facets[i][n];
                const cJSON *count=cJSON_GetObjectItemCaseSensitive(value,"count");
                if(cJSON_IsNumber(count) && count->valueint>0 &&
                   directory_text(value,"value",facet->value,sizeof(facet->value))) {
                    facet->count=(unsigned)count->valueint;
                    ++page->facet_count[i];
                }
            }
        }
        page->total=(unsigned)total->valueint;
        page->status=!strcmp(status,"ready")?WEB_DIRECTORY_READY:
            !strcmp(status,"pending")?WEB_DIRECTORY_PENDING:WEB_DIRECTORY_UNAVAILABLE;
        const cJSON *row;
        cJSON_ArrayForEach(row,rows) {
            web_directory_station_t *station=&page->stations[page->count];
            if(!directory_text(row,"id",station->id,sizeof(station->id)) ||
               !directory_text(row,"name",station->name,sizeof(station->name)) ||
               !directory_text(row,"country",station->country,sizeof(station->country)) ||
               !directory_text(row,"url",station->url,sizeof(station->url)) ||
               (strncmp(station->url,"https://",8) && strncmp(station->url,"http://",7))) {
                ok=false; break;
            }
            if((!page->query.logo_station[0] && !page->count) ||
               !strcmp(page->query.logo_station,station->id))
                directory_logo(cfg,cancel,row,station->id,page);
            ++page->count;
        }
    }
    cJSON_Delete(root);
    return ok;
}

bool web_directory_fetch(const connected_config_t *cfg,const atomic_bool *cancel,
                            web_directory_page_t *page)
{
    static const char *const keys[WEB_FILTER_COUNT]={
        "q","country","region","city","genre","language","codec","bitrate_min","bitrate_max"
    };
    char *url=NULL;
    size_t size=0;
    FILE *out=open_memstream(&url,&size);
    if(!out) return false;
    bool ok=fprintf(out,"%s/api/v1/web/stations?include_facets=1&sort=%s",cfg->origin,
                    page->query.popular?"popular":"name")>=0;
    for(unsigned i=0;ok && i<WEB_FILTER_COUNT;++i)
        ok=directory_parameter(out,keys[i],page->query.filter[i]);
    if(ok) ok=directory_parameter(out,"cursor",page->query.cursor);
    if(fclose(out)) ok=false;
    connected_reply_t reply={0};
    if(ok) ok=connected_http(&(connected_request_t){
        .url=url,.ca_file=cfg->ca_file[0]?cfg->ca_file:NULL,.cancel=cancel,.limit=262144,
        .staging_loopback=cfg->staging},&reply);
    free(url);
    if(ok && reply.status==409) page->status=WEB_DIRECTORY_REFRESH;
    else ok=ok && reply.status==200 && directory_decode(&reply,page,cfg,cancel);
    connected_reply_close(&reply);
    return ok;
}
