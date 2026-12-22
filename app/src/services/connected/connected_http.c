#include "src/services/connected/connected_http.h"
#include <curl/curl.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

extern const unsigned char radio_web_ca[];
extern const unsigned int radio_web_ca_size;
static pthread_once_t init_once=PTHREAD_ONCE_INIT;
static CURLcode init_status;
static void init_http(void) { init_status=curl_global_init(CURL_GLOBAL_DEFAULT); }

typedef struct {
    const connected_request_t *request;
    connected_reply_t *reply;
    size_t capacity;
} transfer_t;

static size_t receive(void *ptr,size_t unit,size_t count,void *opaque)
{
    transfer_t *transfer=opaque;
    connected_reply_t *r=transfer->reply;
    if(unit && count>SIZE_MAX/unit) return 0;
    size_t bytes=unit*count;
    if(bytes>transfer->request->limit-r->size) return 0;
    size_t needed=r->size+bytes+1;
    if(needed>transfer->capacity) {
        size_t next=transfer->capacity*2+4096;
        if(next<needed) next=needed;
        if(next>transfer->request->limit+1) next=transfer->request->limit+1;
        unsigned char *p=realloc(r->data,next);
        if(!p) return 0;
        r->data=p; transfer->capacity=next;
    }
    memcpy(r->data+r->size,ptr,bytes);
    r->size+=bytes; r->data[r->size]=0;
    return bytes;
}

static size_t header(char *line,size_t unit,size_t count,void *opaque)
{
    connected_reply_t *reply=opaque;
    size_t n=unit*count;
    if(n>22 && !strncasecmp(line,"Set-Cookie:",11)) {
        size_t pos=11;
        while(pos<n && line[pos]==' ') ++pos;
        if(n-pos>10 && !memcmp(line+pos,"sessionid=",10)) {
            pos+=10; size_t start=pos;
            while(pos<n && ((line[pos]>='0' && line[pos]<='9') || (line[pos]>='a' && line[pos]<='z'))) ++pos;
            if(pos-start==32 && pos<n && line[pos]==';') { memcpy(reply->session,line+start,32); reply->session[32]=0; }
        }
    }
    if(n>5 && !strncasecmp(line,"ETag:",5)) {
        size_t start=5,end=n;
        while(start<end && (line[start]==' ' || line[start]=='\t')) ++start;
        while(end>start && (line[end-1]=='\r' || line[end-1]=='\n')) --end;
        if(end-start<sizeof(reply->etag) && end>start && line[start]=='"' && line[end-1]=='"') {
            for(size_t i=start;i<end;++i) if((unsigned char)line[i]<32) return 0;
            memcpy(reply->etag,line+start,end-start); reply->etag[end-start]=0;
        }
    }
    return n;
}
static int progress(void *opaque,curl_off_t total,curl_off_t current,curl_off_t uploaded,curl_off_t sent)
{
    (void)total; (void)uploaded; (void)sent;
    const connected_request_t *r=opaque;
    if(r->download_progress && current>=0 && (uint64_t)current<=r->limit)
        r->download_progress(r->progress_context,(size_t)current);
    return r->cancel && atomic_load(r->cancel);
}
void connected_reply_close(connected_reply_t *r)
{ free(r->data); memset(r,0,sizeof(*r)); }

bool connected_http(const connected_request_t *q,connected_reply_t *r)
{
    memset(r,0,sizeof(*r));
    if(!q->url || !q->limit || q->limit>64u*1024*1024) return false;
    bool loopback=q->staging_loopback && !strncmp(q->url,"http://127.0.0.1:",17);
    if(!loopback && strncmp(q->url,"https://",8)) return false;
    const char *authority=strstr(q->url,"://")+3;
    size_t length=strcspn(authority,"/?#");
    if(!length || memchr(authority,'@',length) || strpbrk(q->url,"\\\r\n#")) return false;
    pthread_once(&init_once,init_http);
    if(init_status!=CURLE_OK) return false;
    CURL *c=curl_easy_init();
    if(!c) return false;
    struct curl_slist *headers=NULL,*resolve=NULL;
    char secret[512]={0},tag[128],type[96];
    transfer_t transfer={q,r,0};
    struct curl_blob ca={(void *)radio_web_ca,radio_web_ca_size,CURL_BLOB_NOCOPY};
    bool ok=false;
#define SET(k,v) do { if(curl_easy_setopt(c,k,v)!=CURLE_OK) goto done; } while(0)
    SET(CURLOPT_URL,q->url);
    SET(CURLOPT_PROTOCOLS_STR,loopback?"http":"https");
    SET(CURLOPT_FOLLOWLOCATION,0L); SET(CURLOPT_PROXY,""); SET(CURLOPT_NOSIGNAL,1L);
    SET(CURLOPT_CONNECTTIMEOUT_MS,5000L);
    SET(CURLOPT_TIMEOUT_MS,q->timeout_ms>0?q->timeout_ms:30000L);
    if(q->staging_loopback && !loopback) {
        unsigned a,b,d,e,port;
        int end=0;
        if(sscanf(q->url,"https://%u-%u-%u-%u.sslip.io:%u%n",
                  &a,&b,&d,&e,&port,&end)==5 && end>0 && q->url[end]=='/' &&
           a<=255 && b<=255 && d<=255 && e<=255 && port>0 && port<=65535) {
            char entry[128];
            if(snprintf(entry,sizeof(entry),"%u-%u-%u-%u.sslip.io:%u:%u.%u.%u.%u",
                        a,b,d,e,port,a,b,d,e)>=(int)sizeof(entry)) goto done;
            resolve=curl_slist_append(NULL,entry);
            if(!resolve) goto done;
            SET(CURLOPT_RESOLVE,resolve);
        }
    }
    if(!loopback) {
        if(q->ca_file) { SET(CURLOPT_CAINFO,q->ca_file); }
        else { SET(CURLOPT_CAINFO_BLOB,&ca); }
    }
    const char *values[]={q->bearer,q->etag,q->content_type};
    char *buffers[]={secret,tag,type};
    const size_t sizes[]={sizeof(secret),sizeof(tag),sizeof(type)};
    const char *prefixes[]={"Authorization: Bearer ","If-None-Match: ","Content-Type: "};
    for(size_t i=0;i<3;++i) if(values[i]) {
        if(strpbrk(values[i],"\r\n") || snprintf(buffers[i],sizes[i],"%s%s",prefixes[i],values[i])>=(int)sizes[i]) goto done;
        struct curl_slist *h=curl_slist_append(headers,buffers[i]);
        if(!h) goto done;
        headers=h;
    }
    SET(CURLOPT_HTTPHEADER,headers);
    if(q->post) { SET(CURLOPT_POSTFIELDS,q->post); SET(CURLOPT_POSTFIELDSIZE_LARGE,(curl_off_t)q->post_size); }
    SET(CURLOPT_WRITEFUNCTION,receive); SET(CURLOPT_WRITEDATA,&transfer);
    SET(CURLOPT_HEADERFUNCTION,header); SET(CURLOPT_HEADERDATA,r);
    SET(CURLOPT_XFERINFOFUNCTION,progress); SET(CURLOPT_XFERINFODATA,q); SET(CURLOPT_NOPROGRESS,0L);
    if(curl_easy_perform(c)==CURLE_OK) {
        curl_off_t retry=0;
        curl_easy_getinfo(c,CURLINFO_RETRY_AFTER,&retry);
        r->retry_after=retry>86400?86400:retry>0?(unsigned)retry:0;
        ok=curl_easy_getinfo(c,CURLINFO_RESPONSE_CODE,&r->status)==CURLE_OK;
    }
done:
    curl_easy_cleanup(c); curl_slist_free_all(headers); curl_slist_free_all(resolve);
    return ok;
}

#undef SET

static size_t discard_probe_body(void *data,size_t size,size_t count,void *opaque)
{
    (void)data; (void)opaque;
    /* Abort after the headers. A captive page can be arbitrarily large. */
    (void)size; (void)count;
    return 0;
}

static long probe_wifi(const char *url,bool tls,const atomic_bool *cancel,bool *portal)
{
    if(atomic_load(cancel)) return 0;
    CURL *curl=curl_easy_init();
    if(!curl) return 0;
    long status=0;
    struct curl_blob ca={(void *)radio_web_ca,radio_web_ca_size,CURL_BLOB_NOCOPY};
    connected_request_t request={.cancel=cancel};
#define SET_PROBE(option,value) if(curl_easy_setopt(curl,option,value)!=CURLE_OK) goto done
    SET_PROBE(CURLOPT_URL,url);
    SET_PROBE(CURLOPT_PROTOCOLS_STR,tls?"https":"http");
    SET_PROBE(CURLOPT_INTERFACE,"if!wlan0");
    SET_PROBE(CURLOPT_IPRESOLVE,CURL_IPRESOLVE_V4);
    SET_PROBE(CURLOPT_FOLLOWLOCATION,0L);
    SET_PROBE(CURLOPT_PROXY,"");
    SET_PROBE(CURLOPT_NOSIGNAL,1L);
    SET_PROBE(CURLOPT_CONNECTTIMEOUT_MS,1500L);
    SET_PROBE(CURLOPT_TIMEOUT_MS,2200L);
    SET_PROBE(CURLOPT_WRITEFUNCTION,discard_probe_body);
    SET_PROBE(CURLOPT_XFERINFOFUNCTION,progress);
    SET_PROBE(CURLOPT_XFERINFODATA,&request);
    SET_PROBE(CURLOPT_NOPROGRESS,0L);
    if(tls) { SET_PROBE(CURLOPT_CAINFO_BLOB,&ca); }
    CURLcode outcome=curl_easy_perform(curl);
    if(outcome==CURLE_OK || (!tls && outcome==CURLE_WRITE_ERROR)) {
        curl_easy_getinfo(curl,CURLINFO_RESPONSE_CODE,&status);
        if(!tls) {
            char *content=NULL,*redirect=NULL;
            curl_easy_getinfo(curl,CURLINFO_CONTENT_TYPE,&content);
            curl_easy_getinfo(curl,CURLINFO_REDIRECT_URL,&redirect);
            *portal=status==511 ||
                (status==200 && content && !strncasecmp(content,"text/html",9)) ||
                (status>=300 && status<400 && redirect &&
                 (!strncmp(redirect,"http://",7) || !strncmp(redirect,"https://",8)));
        }
    }
done:
    curl_easy_cleanup(curl);
    return status;
#undef SET_PROBE
}

wifi_internet_t wifi_portal_probe(const atomic_bool *cancel)
{
    pthread_once(&init_once,init_http);
    if(init_status!=CURLE_OK) return WIFI_INTERNET_UNKNOWN;
    bool portal=false;
    (void)probe_wifi(WIFI_PORTAL_HTTP_URL,false,cancel,&portal);
    long https=probe_wifi(WIFI_PORTAL_HTTPS_URL,true,cancel,&portal);
    if(atomic_load(cancel)) return WIFI_INTERNET_UNKNOWN;
    if(portal) return WIFI_INTERNET_PORTAL;
    return https==204?WIFI_INTERNET_AVAILABLE:WIFI_INTERNET_UNKNOWN;
}
