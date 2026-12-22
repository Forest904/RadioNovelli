#include "src/services/connected/connected_release.h"
#include <cJSON.h>
#include <openssl/evp.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

static cJSON *object(const unsigned char *p,size_t n)
{
    if(!p || !n || n>65536 || memchr(p,0,n)) return NULL;
    for(size_t i=0;i+6<=n;++i) if(!memcmp(p+i,"\\u0000",6)) return NULL;
    const char *end=NULL;
    cJSON *root=cJSON_ParseWithLengthOpts((const char *)p,n,&end,0);
    if(!root) return NULL;
    while(end<(const char *)p+n && (*end==' ' || *end=='\n' || *end=='\r' || *end=='\t')) ++end;
    if(end!=(const char *)p+n || !cJSON_IsObject(root)) { cJSON_Delete(root); return NULL; }
    return root;
}
static const cJSON *field(const cJSON *obj,const char *name)
{
    const cJSON *item,*found=NULL;
    cJSON_ArrayForEach(item,obj) {
        if(item->string && !strcmp(item->string,name)) {
            if(found) return NULL;
            found=item;
        }
    }
    return found;
}
static const char *string(const cJSON *obj,const char *name)
{
    const cJSON *item=field(obj,name);
    return cJSON_IsString(item)?item->valuestring:NULL;
}
static bool same(const cJSON *obj,const char *key,const char *expected)
{
    const char *s=string(obj,key);
    return s && !strcmp(s,expected);
}
static size_t decode(const char *s,unsigned char *out,size_t cap)
{
    if(!s) return 0;
    size_t n=strlen(s);
    if(n<4 || n%4 || n/4*3>cap) return 0;
    int bytes=EVP_DecodeBlock(out,(const unsigned char *)s,(int)n);
    if(bytes<0) return 0;
    return (size_t)bytes-(s[n-1]=='=')-(s[n-2]=='=');
}
bool connected_bytes_match(const unsigned char *data,size_t size,const char *hex)
{
    unsigned char digest[EVP_MAX_MD_SIZE];
    unsigned len=0;
    if(!hex || strlen(hex)!=64 || !EVP_Digest(data,size,digest,&len,EVP_sha256(),NULL) || len!=32) return false;
    const char digits[]="0123456789abcdef";
    for(unsigned i=0;i<32;++i) if(hex[2*i]!=digits[digest[i]>>4] || hex[2*i+1]!=digits[digest[i]&15]) return false;
    return true;
}
bool connected_release_verify(const unsigned char *envelope,size_t length,const unsigned char key[32],
                              const char *model,const char *installed,const char *offered,connected_release_t *out)
{
    memset(out,0,sizeof(*out));
    cJSON *env=object(envelope,length),*manifest=NULL;
    unsigned char *payload=malloc(49152),signature[66];
    EVP_PKEY *pub=NULL;
    EVP_MD_CTX *ctx=NULL;
    bool ok=false;
    if(!env || !payload || decode(string(env,"signature"),signature,sizeof(signature))!=64) goto done;
    size_t bytes=decode(string(env,"payload"),payload,49152);
    pub=EVP_PKEY_new_raw_public_key(EVP_PKEY_ED25519,NULL,key,32);
    ctx=EVP_MD_CTX_new();
    if(!bytes || !pub || !ctx || EVP_DigestVerifyInit(ctx,NULL,NULL,NULL,pub)!=1 ||
       EVP_DigestVerify(ctx,signature,64,payload,bytes)!=1) goto done;
    manifest=object(payload,bytes);
    const cJSON *schema=field(manifest,"schema"),*from=field(manifest,"from_versions"),*entry;
    if(!cJSON_IsNumber(schema) || schema->valuedouble!=1 || !same(manifest,"model",model) ||
       !same(manifest,"kind","app") || !same(manifest,"version",offered) || !strcmp(installed,offered) ||
       !cJSON_IsArray(from)) goto done;
    bool compatible=false;
    cJSON_ArrayForEach(entry,from) {
        if(!cJSON_IsString(entry) || !*entry->valuestring) goto done;
        if(!strcmp(entry->valuestring,installed)) compatible=true;
    }
    if(!compatible) goto done;
    const cJSON *bundle=field(manifest,"bundle");
    const char *notes=string(manifest,"notes"),*hash=string(bundle,"sha256");
    const cJSON *size=field(bundle,"size");
    if(!notes || !notes[0] || strlen(notes)>=sizeof(out->notes) || !*offered || strlen(offered)>=sizeof(out->version) ||
       !hash || strlen(hash)!=64 || strspn(hash,"0123456789abcdef")!=64 || !cJSON_IsNumber(size) ||
       !(size->valuedouble>=1 && size->valuedouble<=64*1024*1024) || size->valuedouble!=(size_t)size->valuedouble) goto done;
    char path[80]; snprintf(path,sizeof(path),"/artifacts/%s",hash);
    if(!same(bundle,"url",path)) goto done;
    strcpy(out->path,path); strcpy(out->sha256,hash); strcpy(out->notes,notes);
    strcpy(out->version,offered); out->bytes=(size_t)size->valuedouble; ok=true;
done:
    EVP_MD_CTX_free(ctx); EVP_PKEY_free(pub); free(payload);
    cJSON_Delete(manifest); cJSON_Delete(env); return ok;
}
