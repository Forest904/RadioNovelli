#define _GNU_SOURCE
#include "src/services/connected/connected_client.h"
#include <cJSON.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static const char *member(const cJSON *obj,const char *name)
{ return cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(obj,name)); }
static bool copy_text(char *dst,size_t cap,const char *s)
{
    if(!s || !s[0] || strlen(s)>=cap || strpbrk(s,"\r\n")) return false;
    strcpy(dst,s); return true;
}
static cJSON *parse(const unsigned char *data,size_t n)
{
    if(!data || !n || memchr(data,0,n)) return NULL;
    const char *end=NULL;
    cJSON *root=cJSON_ParseWithLengthOpts((const char *)data,n,&end,0);
    if(!root) return NULL;
    while(end<(const char *)data+n && strchr(" \t\n\r",*end)) ++end;
    if(end!=(const char *)data+n || !cJSON_IsObject(root)) { cJSON_Delete(root); return NULL; }
    return root;
}
bool connected_config_read(const char *path,connected_config_t *cfg)
{
    memset(cfg,0,sizeof(*cfg));
    int fd=open(path,O_RDONLY|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK);
    if(fd<0) return false;
    unsigned char raw[4096];
    struct stat st;
    ssize_t n=-1;
    if(!fstat(fd,&st) && S_ISREG(st.st_mode) && st.st_uid==geteuid() && !(st.st_mode&077) &&
       st.st_size>0 && st.st_size<(off_t)sizeof(raw)) n=read(fd,raw,sizeof(raw));
    close(fd);
    cJSON *obj=n>0 && n==st.st_size?parse(raw,(size_t)n):NULL;
    explicit_bzero(raw,sizeof(raw));
    if(!obj) return false;
    const char *environment=member(obj,"environment"),*hex=member(obj,"release_key");
    const cJSON *cohort=cJSON_GetObjectItemCaseSensitive(obj,"cohort");
    cfg->staging=environment && !strcmp(environment,"staging");
    bool ok=environment && (cfg->staging || !strcmp(environment,"production")) &&
        copy_text(cfg->origin,sizeof(cfg->origin),member(obj,"origin")) &&
        copy_text(cfg->token,sizeof(cfg->token),member(obj,"token")) &&
        cJSON_IsNumber(cohort) && cohort->valuedouble>=0 && cohort->valuedouble<=99 &&
        cohort->valuedouble==cohort->valueint && hex && strlen(hex)==64 && strspn(hex,"0123456789abcdef")==64;
    if(ok) {
        bool tls=!strncmp(cfg->origin,"https://",8);
        const char *authority=tls?cfg->origin+8:cfg->origin+strlen(cfg->origin);
        if(!tls && cfg->staging && !strncmp(cfg->origin,"http://127.0.0.1:",17)) authority=cfg->origin+7;
        ok=*authority && !strpbrk(authority,"/@?#\\ \t");
        for(unsigned i=0;i<32;++i) cfg->public_key[i]=(unsigned char)strtoul((char[]){hex[2*i],hex[2*i+1],0},NULL,16);
        cfg->cohort=(unsigned)cohort->valueint;
        cfg->diagnostics=cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(obj,"diagnostics"));
        const char *ca=member(obj,"ca_file");
        if(ca) ok=ok && cfg->staging && ca[0]=='/' && copy_text(cfg->ca_file,sizeof(cfg->ca_file),ca);
    }
    cJSON_Delete(obj);
    if(!ok) explicit_bzero(cfg,sizeof(*cfg));
    return ok;
}
bool connected_descriptor(const void *json,connected_artifact_t *out)
{
    const cJSON *obj=json,*size=cJSON_GetObjectItemCaseSensitive(obj,"size");
    const char *hash=member(obj,"sha256"),*path=member(obj,"url");
    if(!hash || strlen(hash)!=64 || strspn(hash,"0123456789abcdef")!=64 || !path ||
       strncmp(path,"/artifacts/",11) || strcmp(path+11,hash) || !cJSON_IsNumber(size) ||
       !(size->valuedouble>0 && size->valuedouble<=64*1024*1024) || size->valuedouble!=(size_t)size->valuedouble) return false;
    strcpy(out->path,path); strcpy(out->hash,hash); out->size=(size_t)size->valuedouble;
    return true;
}
static bool send_request(const connected_config_t *cfg,const char *path,connected_request_t *q,connected_reply_t *reply)
{
    char url[512];
    if(snprintf(url,sizeof(url),"%s%s",cfg->origin,path)>=(int)sizeof(url)) return false;
    q->url=url; q->staging_loopback=cfg->staging; q->ca_file=cfg->ca_file[0]?cfg->ca_file:NULL;
    return connected_http(q,reply);
}
bool connected_sync(const connected_config_t *cfg,const char *etag,const atomic_bool *cancel,
                    connected_offer_t *offer,connected_reply_t *reply)
{
    char path[160];
    snprintf(path,sizeof(path),"/api/v1/sync?model=%s&app=%s&schema=1&cohort=%u",
             RADIO_CONNECTED_MODEL,RADIO_CONNECTED_VERSION,cfg->cohort);
    connected_request_t q={.cancel=cancel,.etag=etag && *etag?etag:NULL,.limit=65536};
    memset(offer,0,sizeof(*offer));
    if(!send_request(cfg,path,&q,reply)) return false;
    if(reply->status==304) return q.etag!=NULL;
    if(reply->status!=200) return false;
    cJSON *root=parse(reply->data,reply->size);
    const cJSON *schema=cJSON_GetObjectItemCaseSensitive(root,"schema"),*catalogs=cJSON_GetObjectItemCaseSensitive(root,"catalogs");
    const cJSON *fm=cJSON_GetObjectItemCaseSensitive(catalogs,"fm"),*web=cJSON_GetObjectItemCaseSensitive(catalogs,"web");
    const cJSON *release=cJSON_GetObjectItemCaseSensitive(root,"release");
    bool ok=cJSON_IsNumber(schema) && schema->valuedouble==1 && cJSON_IsObject(catalogs) &&
        (!fm || connected_descriptor(fm,&offer->fm)) && (!web || connected_descriptor(web,&offer->web)) &&
        (!release || (connected_descriptor(release,&offer->release) &&
                      copy_text(offer->version,sizeof(offer->version),member(release,"version"))));
    cJSON_Delete(root); return ok;
}
bool connected_artifact_progress(const connected_config_t *cfg,const connected_artifact_t *a,size_t limit,
                                 const atomic_bool *cancel,connected_reply_t *r,
                                 void (*progress)(void *,size_t),void *context)
{
    if(!a->size || a->size>limit) return false;
    connected_request_t q={.limit=a->size,.cancel=cancel,.download_progress=progress,.progress_context=context};
    return send_request(cfg,a->path,&q,r) && r->status==200 && r->size==a->size &&
           connected_bytes_match(r->data,r->size,a->hash);
}
bool connected_artifact(const connected_config_t *cfg,const connected_artifact_t *artifact,size_t limit,
                        const atomic_bool *cancel,connected_reply_t *reply)
{
    return connected_artifact_progress(cfg,artifact,limit,cancel,reply,NULL,NULL);
}

bool connected_release_offer(const connected_config_t *cfg,const connected_offer_t *offer,
                             const atomic_bool *cancel,connected_release_t *release)
{
    connected_reply_t reply={0};
    bool ok=connected_artifact(cfg,&offer->release,65536,cancel,&reply) &&
        connected_release_verify(reply.data,reply.size,cfg->public_key,RADIO_CONNECTED_MODEL,
                                 RADIO_CONNECTED_VERSION,offer->version,release);
    connected_reply_close(&reply); return ok;
}
bool connected_post(const connected_config_t *cfg,const char *path,const char *type,
                    const void *data,size_t size,const atomic_bool *cancel,connected_reply_t *r)
{
    if(strcmp(path,"/api/v1/diagnostics") && strcmp(path,"/api/v1/music/recognize") &&
       strcmp(path,"/api/v1/youtube/search")) return false;
    connected_request_t q={.bearer=cfg->token,.content_type=type,.post=data,.post_size=size,.limit=65536,.cancel=cancel};
    return send_request(cfg,path,&q,r);
}

static bool device_status(const connected_config_t *cfg,const char *downloaded,
                          const char *event_json,const atomic_bool *cancel)
{
    cJSON *status=cJSON_CreateObject();
    char *body=NULL;
    if(status && cJSON_AddStringToObject(status,"model",RADIO_CONNECTED_MODEL) &&
       cJSON_AddStringToObject(status,"app",RADIO_CONNECTED_VERSION) &&
       cJSON_AddNumberToObject(status,"cohort",cfg->cohort) &&
       (!downloaded[0] || cJSON_AddStringToObject(status,"downloaded",downloaded)))
        if(!event_json || cJSON_AddRawToObject(status,"update_event",event_json))
            body=cJSON_PrintUnformatted(status);
    cJSON_Delete(status);
    if(!body) return false;
    connected_request_t request={.bearer=cfg->token,.content_type="application/json",
        .post=body,.post_size=strlen(body),.limit=1024,.timeout_ms=4000,.cancel=cancel};
    connected_reply_t reply={0};
    bool sent=send_request(cfg,"/api/v1/device/status",&request,&reply) && reply.status==204;
    free(body);
    connected_reply_close(&reply);
    return sent;
}

bool connected_device_status(const connected_config_t *cfg,const char *downloaded,const atomic_bool *cancel)
{
    return device_status(cfg,downloaded,NULL,cancel);
}

bool connected_update_event(const connected_config_t *cfg,const char *event_json,const atomic_bool *cancel)
{
    return device_status(cfg,"",event_json,cancel);
}

youtube_search_result_t connected_youtube_search(const connected_config_t *cfg,const char *query,
                                                  const atomic_bool *cancel)
{
    youtube_search_result_t result={.state=YOUTUBE_UNAVAILABLE};
    cJSON *request=cJSON_CreateObject();
    char *body=cJSON_AddStringToObject(request,"query",query)?cJSON_PrintUnformatted(request):NULL;
    cJSON_Delete(request);
    if(!body) return result;
    connected_request_t q={.bearer=cfg->token,.content_type="application/json",.post=body,
        .post_size=strlen(body),.limit=4096,.cancel=cancel,.timeout_ms=6000};
    connected_reply_t reply={0};
    if(send_request(cfg,"/api/v1/youtube/search",&q,&reply)) {
        if(reply.status==204) result.state=YOUTUBE_EMPTY;
        if(reply.status==429) result.state=YOUTUBE_LIMITED;
        if(reply.status==200) {
            cJSON *data=parse(reply.data,reply.size);
            const char *url=member(data,"url");
            const char prefix[]="https://www.youtube.com/embed/";
            if(url && !strncmp(url,prefix,sizeof(prefix)-1)) {
                const char *id=url+sizeof(prefix)-1;
                if(strspn(id,"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-")==11 &&
                   !strcmp(id+11,"?autoplay=1")) {
                    memcpy(result.video_id,id,11);
                    result.state=YOUTUBE_FOUND;
                }
            }
            cJSON_Delete(data);
        }
    }
    connected_reply_close(&reply);
    free(body);
    return result;
}

bool connected_support_exchange(const connected_config_t *cfg,const char *body,
                                const atomic_bool *cancel,connected_reply_t *reply)
{
    connected_request_t request={.bearer=cfg->token,.post=body,.post_size=body?strlen(body):0,
        .content_type=body?"application/json":NULL,.limit=1024,.timeout_ms=6000,.cancel=cancel};
    return send_request(cfg,"/api/v1/support/report",&request,reply);
}
