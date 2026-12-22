#include <mbedtls/pkcs5.h>
#include <mbedtls/platform_util.h>
#include "src/core/connectivity/wifi.h"
#include "src/core/system/form.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
static int hexval(char c)
{
    if(c>='0' && c<='9') return c-'0';
    if(c>='a' && c<='f') return c-'a'+10;
    if(c>='A' && c<='F') return c-'A'+10;
    return -1;
}
bool wifi_decode_ssid(const char *s,wifi_network_t *n)
{
    wifi_network_t decoded=*n;
    wifi_network_t *destination=n;
    n=&decoded;
    unsigned length=0;
    while(*s) {
        unsigned char c=(unsigned char)*s++;
        if(c=='\\') {
            c=(unsigned char)*s++;
            if(c=='x') {
                if(!s[0] || !s[1] || hexval(s[0])<0 || hexval(s[1])<0) return false;
                c=(unsigned char)(hexval(s[0])*16+hexval(s[1])); s+=2;
            } else if(c!='\\' && c!='"') return false;
        }
        if(c<32 || c==127 || length==32) return false;
        n->ssid[length++]=(char)c;
    }
    n->ssid[length]=0;
    if(form_validate(FORM_NAME,n->ssid)!=FORM_VALID) return false;
    for(unsigned i=0;i<length;++i) snprintf(n->hex+i*2,3,"%02x",(unsigned char)n->ssid[i]);
    *destination=decoded;
    return true;
}
static bool token(const char *list,const char *word)
{
    size_t n=strlen(word);
    for(const char *p=list;*p;) {
        size_t len=strcspn(p,"+");
        if(len==n && !strncmp(p,word,n)) return true;
        p+=len; if(*p) ++p;
    }
    return false;
}
static void security(const char *flags,wifi_network_t *n)
{
    bool rsn=false,wpa=false,sae=false,eap=false,owe=false,wep=false,unknown=false,ess=false;
    bool ccmp=false,tkip=false;
    const char *p=flags;
    while(*p) {
        if(*p++!='[') { unknown=true; break; }
        const char *end=strchr(p,']'); char group[160];
        if(!end || (size_t)(end-p)>=sizeof(group)) { unknown=true; break; }
        memcpy(group,p,(size_t)(end-p)); group[end-p]=0; p=end+1;
        if(!strcmp(group,"ESS")) { ess=true; continue; }
        if(!strcmp(group,"WEP")) { wep=true; continue; }
        if(!strcmp(group,"WPS") || !strcmp(group,"WPS-PBC") || !strcmp(group,"WPS-PIN") ||
           !strcmp(group,"MFPC") || !strcmp(group,"MFPR") || !strcmp(group,"UTF-8")) continue;
        if(!strcmp(group,"OWE-TRANS")) { owe=true; continue; }
        bool is_rsn=!strncmp(group,"WPA2-",5) || !strncmp(group,"RSN-",4);
        bool is_wpa=!strncmp(group,"WPA-",4);
        if(!is_rsn && !is_wpa) { unknown=true; continue; }
        char *akm=group+(!strncmp(group,"WPA2-",5)?5:4);
        char *cipher=strrchr(akm,'-');
        if(!cipher) { unknown=true; continue; }
        *cipher++=0;
        /* WPA1 Enterprise is outside this release: never classify it Open. */
        if(is_wpa && !token(akm,"PSK")) { unknown=true; continue; }
        char known[160]; snprintf(known,sizeof(known),"%s",akm); char *save=NULL;
        for(char *method=strtok_r(known,"+",&save);method;method=strtok_r(NULL,"+",&save))
            if(strcmp(method,"PSK") && strcmp(method,"PSK-SHA256") && strcmp(method,"SAE") &&
               strcmp(method,"EAP") && strcmp(method,"EAP-SHA256") && strcmp(method,"OWE") &&
               strcmp(method,"FT/PSK") && strcmp(method,"FT/SAE") && strcmp(method,"FT/EAP")) unknown=true;
        bool aes=token(cipher,"CCMP"),legacy=token(cipher,"TKIP");
        if(!aes && !legacy) { unknown=true; continue; }
        ccmp|=aes; tkip|=legacy;
        if(token(akm,"PSK") || token(akm,"PSK-SHA256")) { if(is_rsn) rsn=true; else wpa=true; }
        if(is_rsn && token(akm,"SAE")) sae=true;
        if(is_rsn && (token(akm,"EAP") || token(akm,"EAP-SHA256"))) eap=true;
        if(is_rsn && token(akm,"OWE")) owe=true;
        if(!token(akm,"PSK") && !token(akm,"PSK-SHA256") && !token(akm,"SAE") && !token(akm,"EAP") &&
           !token(akm,"EAP-SHA256") && !token(akm,"OWE")) unknown=true;
    }
    n->tkip=tkip;
    n->security=(!ess || unknown || ((sae || owe) && !ccmp && !strstr(flags,"[OWE-TRANS]")))?WIFI_UNSUPPORTED:owe?WIFI_OWE:eap?WIFI_EAP:
        sae&&rsn?WIFI_TRANSITION:sae?WIFI_SAE:rsn?WIFI_WPA2:wpa?WIFI_WPA:wep?WIFI_WEP:WIFI_OPEN;
}
void wifi_parse_scan(char *text,wifi_state_t *state)
{
    state->count=0;
    char *save=NULL;
    for(char *line=strtok_r(text,"\n",&save);line;line=strtok_r(NULL,"\n",&save)) {
        char *fields[5]; fields[0]=line;
        bool valid=true;
        for(unsigned i=1;i<5;++i) {
            char *tab=strchr(fields[i-1],'\t');
            if(!tab) { valid=false; break; }
            *tab=0; fields[i]=tab+1;
        }
        if(!valid || strlen(fields[0])!=17) continue;
        wifi_network_t n={0};
        bool named=wifi_decode_ssid(fields[4],&n);
        if(!named) {
            memset(&n,0,sizeof(n));
            snprintf(n.ssid,sizeof(n.ssid),"%s",fields[4][0]?"Nome rete non leggibile":"Rete nascosta");
        }
        snprintf(n.bssid,sizeof(n.bssid),"%s",fields[0]);
        char *end; long signal=strtol(fields[2],&end,10);
        if(*end || signal>0 || signal< -150) continue;
        n.signal=(int)signal;
        security(fields[3],&n);
        n.supported=named && n.security!=WIFI_UNSUPPORTED;
        unsigned i;
        for(i=0;i<state->count;++i)
            if(!strcmp(n.hex,state->networks[i].hex) && n.security==state->networks[i].security &&
               n.tkip==state->networks[i].tkip && n.supported==state->networks[i].supported &&
               (named || !strcmp(n.bssid,state->networks[i].bssid))) break;
        if(i<state->count) { if(n.signal>state->networks[i].signal) state->networks[i]=n; }
        else if(state->count<WIFI_MAX_NETWORKS) state->networks[state->count++]=n;
    }
    for(unsigned i=0;i<state->count;++i) for(unsigned j=i+1;j<state->count;++j)
        if(state->networks[j].signal>state->networks[i].signal) {
            wifi_network_t n=state->networks[i]; state->networks[i]=state->networks[j]; state->networks[j]=n;
        }
}
bool wifi_password_valid(const char *p)
{
    if(!p) return false;
    size_t len=strlen(p);
    if(len<8 || len>63) return false;
    for(size_t i=0;i<len;++i) if((unsigned char)p[i]<32 || (unsigned char)p[i]>126) return false;
    return true;
}
const char *wifi_security_name(wifi_security_t s)
{
    static const char *const names[]={"WPA2","Aperta","WPA (obsoleto)","WPA3-SAE",
        "WPA2/WPA3","OWE","Enterprise","WPA3-Enterprise","WEP (obsoleto)","Non supportata"};
    return (unsigned)s<=WIFI_UNSUPPORTED?names[s]:names[WIFI_UNSUPPORTED];
}
bool wifi_is_enterprise(const wifi_network_t *n)
{ return n && (n->security==WIFI_EAP || n->security==WIFI_EAP3); }
bool wifi_certificate_id_valid(const char *id)
{
    size_t len=strnlen(id,33);
    if(!len || len>32) return false;
    for(size_t i=0;i<len;++i) if(!((id[i]>='a'&&id[i]<='z') ||
        (id[i]>='0'&&id[i]<='9') || id[i]=='-' || id[i]=='_')) return false;
    return true;
}
static bool hex_text(const char *p,size_t len)
{ for(size_t i=0;i<len;++i) if(hexval(p[i])<0) return false; return true; }
static bool text_ok(const char *p,size_t cap,bool empty)
{
    size_t len=strnlen(p,cap);
    if(len==cap) return false;
    if(!len) return empty;
    return form_validate(FORM_PASSWORD,p)==FORM_VALID;
}
bool wifi_credentials_valid(const wifi_network_t *n,const char *p)
{
    if(!n || !p || !n->supported || (unsigned)n->security>=WIFI_UNSUPPORTED) return false;
    if(!text_ok(n->identity,sizeof(n->identity),true) ||
       !text_ok(n->anonymous,sizeof(n->anonymous),true) ||
       !text_ok(n->domain,sizeof(n->domain),true) ||
       strnlen(n->certificate,sizeof(n->certificate))==sizeof(n->certificate)) return false;
    size_t h=strnlen(n->hex,sizeof(n->hex)),len=strnlen(p,WIFI_SECRET_SIZE);
    if(!h || h>64 || h%2 || !hex_text(n->hex,h) || len==WIFI_SECRET_SIZE) return false;
    if(n->security==WIFI_OPEN || n->security==WIFI_OWE) return !len;
    if(n->security==WIFI_SAE) return text_ok(p,WIFI_SECRET_SIZE,false);
    if(n->security==WIFI_WEP) {
        bool ascii=true; for(size_t i=0;i<len;++i) if((unsigned char)p[i]<32 || (unsigned char)p[i]>126) ascii=false;
        return n->wep_index<4 && (((len==10 || len==26) && hex_text(p,len)) || ((len==5 || len==13) && ascii));
    }
    if(wifi_is_enterprise(n)) {
        if((unsigned)n->eap>WIFI_TLS || !text_ok(n->identity,sizeof(n->identity),false) ||
           !text_ok(n->anonymous,sizeof(n->anonymous),true) || !wifi_certificate_id_valid(n->certificate)) return false;
        size_t d=strnlen(n->domain,sizeof(n->domain));
        if(!d || d==sizeof(n->domain) || n->domain[0]=='.' || n->domain[d-1]=='.') return false;
        for(size_t i=0;i<d;++i) if(!((n->domain[i]>='a'&&n->domain[i]<='z') ||
            (n->domain[i]>='A'&&n->domain[i]<='Z') || (n->domain[i]>='0'&&n->domain[i]<='9') ||
            n->domain[i]=='-' || n->domain[i]=='.')) return false;
        return text_ok(p,WIFI_SECRET_SIZE,n->eap==WIFI_TLS);
    }
    if(n->security==WIFI_TRANSITION) return wifi_password_valid(p);
    return wifi_password_valid(p) || (len==64 && hex_text(p,len));
}
typedef struct { char *out; size_t cap,used; bool ok; } config_t;
static void append(config_t *b,const char *format,...)
{
    if(!b->ok) return;
    va_list args; va_start(args,format);
    int count=vsnprintf(b->out+b->used,b->cap-b->used,format,args); va_end(args);
    if(count<0 || (size_t)count>=b->cap-b->used) b->ok=false;
    else b->used+=(size_t)count;
}
static void quoted(config_t *b,const char *key,const char *value)
{
    /* Plain quoted supplicant strings do not decode backslash escapes. */
    if(strpbrk(value,"\\\"")) {
        append(b,"%s=",key);
        for(const unsigned char *p=(const unsigned char *)value;*p;++p) append(b,"%02x",*p);
        append(b,"\n");
    } else append(b,"%s=\"%s\"\n",key,value);
}
bool wifi_config(char *out,size_t size,const wifi_network_t *n,const char *p)
{
    if(!out || !size) return false;
    out[0]=0;
    if(!wifi_credentials_valid(n,p)) return false;
    config_t b={out,size,0,true};
    append(&b,"ctrl_interface=/run/radio4g-wifi/ctrl\nupdate_config=0\nsae_pwe=2\nnetwork={\nssid=%s\n",n->hex);
    if(n->hidden) append(&b,"scan_ssid=1\n");
    if(n->security==WIFI_OPEN) append(&b,"key_mgmt=NONE\n");
    else if(n->security==WIFI_WEP) {
        append(&b,"key_mgmt=NONE\nauth_alg=%s\nwep_tx_keyidx=%u\n",n->wep_shared?"SHARED":"OPEN",n->wep_index);
        char key[16]; snprintf(key,sizeof(key),"wep_key%u",n->wep_index);
        if(strlen(p)==10 || strlen(p)==26) append(&b,"%s=%s\n",key,p); else quoted(&b,key,p);
    } else {
        const char *akm=n->security==WIFI_SAE?"SAE":n->security==WIFI_TRANSITION?"SAE WPA-PSK":
            n->security==WIFI_OWE?"OWE":n->security==WIFI_EAP?"WPA-EAP WPA-EAP-SHA256":
            n->security==WIFI_EAP3?"WPA-EAP-SHA256":n->security==WIFI_WPA2?"WPA-PSK WPA-PSK-SHA256":"WPA-PSK";
        if(n->security==WIFI_WPA || n->security==WIFI_WPA2 || n->security==WIFI_TRANSITION) {
            if(strlen(p)==64) append(&b,"psk=%s\n",p);
            else {
                unsigned char salt[32], key[32]={0}; size_t len=strlen(n->hex)/2;
                for(size_t i=0;i<len;++i) { unsigned byte; sscanf(n->hex+2*i,"%2x",&byte); salt[i]=(unsigned char)byte; }
                if(mbedtls_pkcs5_pbkdf2_hmac_ext(MBEDTLS_MD_SHA1,(const unsigned char *)p,strlen(p),salt,len,4096,32,key)) b.ok=false;
                append(&b,"psk=");
                for(size_t i=0;i<sizeof(key);++i) append(&b,"%02x",key[i]);
                append(&b,"\n");
                mbedtls_platform_zeroize(key,sizeof(key));
            }
        }
        if(n->security==WIFI_SAE || n->security==WIFI_TRANSITION) quoted(&b,"sae_password",p);
        const char *cipher=(n->security==WIFI_WPA || n->tkip)?"CCMP TKIP":"CCMP";
        if(n->security==WIFI_SAE || n->security==WIFI_TRANSITION || n->security==WIFI_OWE || n->security==WIFI_EAP3) cipher="CCMP";
        append(&b,"key_mgmt=%s\nproto=%s\npairwise=%s\ngroup=%s\n",akm,n->security==WIFI_WPA?"WPA":"RSN",cipher,cipher);
        unsigned pmf=(n->security==WIFI_SAE || n->security==WIFI_OWE || n->security==WIFI_EAP3)?2:1;
        append(&b,"ieee80211w=%u\n",n->security==WIFI_WPA?0:pmf);
        if(n->security==WIFI_OWE) append(&b,"owe_only=1\n");
        if(wifi_is_enterprise(n)) {
            quoted(&b,"identity",n->identity);
            if(n->anonymous[0]) quoted(&b,"anonymous_identity",n->anonymous);
            quoted(&b,"domain_suffix_match",n->domain);
            char path[160];
            snprintf(path,sizeof(path),"/persist/radio4g-data/wifi-certificates/%s/ca.pem",n->certificate);
            quoted(&b,"ca_cert",path);
            append(&b,"eap=%s\n",n->eap==WIFI_TLS?"TLS":n->eap==WIFI_PEAP?"PEAP":"TTLS");
            if(n->eap==WIFI_TLS) {
                snprintf(path,sizeof(path),"/persist/radio4g-data/wifi-certificates/%s/client.pem",n->certificate);
                quoted(&b,"client_cert",path);
                snprintf(path,sizeof(path),"/persist/radio4g-data/wifi-certificates/%s/key.pem",n->certificate);
                quoted(&b,"private_key",path);
                if(*p) quoted(&b,"private_key_passwd",p);
            } else {
                quoted(&b,"phase2",n->eap==WIFI_TTLS_PAP?"auth=PAP":"auth=MSCHAPV2");
                quoted(&b,"password",p);
            }
        }
    }
    append(&b,"}\n");
    if(!b.ok) { volatile char *v=out; for(size_t i=0;i<size;++i) v[i]=0; }
    return b.ok;
}
