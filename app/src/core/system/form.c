#include "src/core/system/form.h"
#include "src/core/connectivity/cellular.h"
#include <stdint.h>
#include <string.h>
#include "src/core/system/time_policy.h"

size_t form_limit(form_kind_t kind)
{
    return kind==FORM_NAME?96:kind==FORM_URL?1024:kind==FORM_PASSWORD?128:kind==FORM_DATETIME?16:kind==FORM_APN?100:kind==FORM_PIN?8:0;
}
static bool valid_text(const unsigned char *s)
{
    while(*s) {
        uint32_t value=*s++; unsigned extra; uint32_t minimum;
        if(value<0x80) { if(value<32 || value==127) return false; continue; }
        if(value>=0xc2 && value<=0xdf) { extra=1; value&=31; minimum=0x80; }
        else if(value>=0xe0 && value<=0xef) { extra=2; value&=15; minimum=0x800; }
        else if(value>=0xf0 && value<=0xf4) { extra=3; value&=7; minimum=0x10000; }
        else return false;
        for(unsigned i=0;i<extra;++i) {
            if((*s&0xc0)!=0x80) return false;
            value=(value<<6)|(*s++&63);
        }
        if(value<minimum || value>0x10ffff || (value>=0xd800 && value<=0xdfff) ||
           (value>=0x80 && value<=0x9f)) return false;
    }
    return true;
}
static bool hex(unsigned char c)
{
    return (c>='0' && c<='9') || (c>='a' && c<='f') || (c>='A' && c<='F');
}
static bool valid_url(const char *text)
{
    const char *host;
    if(strncmp(text,"https://",8)==0) host=text+8;
    else if(strncmp(text,"http://",7)==0) host=text+7;
    else return false;
    const char *end=host+strcspn(host,"/?#");
    if(end==host) return false;
    for(const char *p=host;p<end;++p) if(*p=='@') return false;
    const char *port=NULL;
    if(*host=='[') {
        const char *close=memchr(host,']',(size_t)(end-host));
        if(!close || close==host+1) return false;
        bool colon=false;
        for(const char *p=host+1;p<close;++p) {
            if(*p==':') colon=true;
            else if(!hex((unsigned char)*p) && *p!='.') return false;
        }
        if(!colon) return false;
        if(close+1<end) { if(close[1]!=':') return false; port=close+2; }
    } else {
        const char *stop=memchr(host,':',(size_t)(end-host));
        if(!stop) stop=end; else port=stop+1;
        if(stop==host) return false;
        for(const char *p=host;p<stop;++p) {
            unsigned char c=(unsigned char)*p;
            if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='.')) return false;
        }
    }
    if(port) {
        unsigned number=0;
        if(port==end) return false;
        for(const char *p=port;p<end;++p) {
            if(*p<'0'||*p>'9') return false;
            number=number*10+(unsigned)(*p-'0');
            if(number>65535) return false;
        }
        if(number==0) return false;
    }
    for(const char *p=text;*p;++p) {
        unsigned char c=(unsigned char)*p;
        if(c<=32 || c>=127 || c=='\\' || c=='"' || c=='<' || c=='>') return false;
        if(c=='%') { if(!p[1] || !p[2] || !hex((unsigned char)p[1]) || !hex((unsigned char)p[2])) return false; p+=2; }
    }
    return true;
}
form_error_t form_validate(form_kind_t kind,const char *text)
{
    size_t limit=form_limit(kind);
    if(!text || !*text) return FORM_REQUIRED;
    if(!limit || strlen(text)>limit) return FORM_TOO_LONG;
    if(!valid_text((const unsigned char *)text)) return FORM_BAD_TEXT;
    if(kind==FORM_APN && !cellular_apn_valid(text)) return FORM_BAD_TEXT;
    if(kind==FORM_PIN && !cellular_pin_valid(text)) return FORM_BAD_TEXT;
    if(kind==FORM_URL && !valid_url(text)) return FORM_BAD_URL;
    if(kind==FORM_DATETIME && !time_parse_italy(text,NULL)) return FORM_BAD_DATETIME;
    if(kind==FORM_NAME && strspn(text," ")==strlen(text)) return FORM_REQUIRED;
    return FORM_VALID;
}
const char *form_error_text(form_error_t error)
{
    switch(error) {
        case FORM_REQUIRED: return "Completa il campo.";
        case FORM_TOO_LONG: return "Testo troppo lungo.";
        case FORM_BAD_TEXT: return "Il testo contiene caratteri non validi.";
        case FORM_BAD_URL: return "Inserisci un URL http:// o https:// valido, senza credenziali.";
        case FORM_BAD_DATETIME: return "Usa AAAA-MM-GG HH:MM, ora italiana; controlla il cambio d'ora.";
        default: return "";
    }
}
void form_cancel(form_t *f)
{
    volatile unsigned char *bytes=(volatile unsigned char *)f;
    for(size_t i=0;i<sizeof(*f);++i) bytes[i]=0;
}
bool form_open(form_t *f,form_kind_t kind,const char *initial)
{
    form_cancel(f);
    if(!initial || !form_limit(kind) || strlen(initial)>form_limit(kind)) return false;
    f->kind=kind; f->active=true;
    return form_set(f,initial);
}
bool form_set(form_t *f,const char *text)
{
    if(!f->active || !text || strlen(text)>form_limit(f->kind)) return false;
    size_t length=strlen(text);
    memmove(f->draft,text,length+1);
    memset(f->draft+length+1,0,sizeof(f->draft)-length-1);
    return true;
}
form_error_t form_commit(form_t *f,char *destination,size_t capacity)
{
    if(!f->active) return FORM_REQUIRED;
    form_error_t error=form_validate(f->kind,f->draft);
    if(error!=FORM_VALID) return error;
    if(!destination || strlen(f->draft)>=capacity) return FORM_TOO_LONG;
    memcpy(destination,f->draft,strlen(f->draft)+1);
    form_cancel(f);
    return FORM_VALID;
}
