#include "core/wifi.h"
#include "core/form.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int hexval(char c)
{
    if(c>='0' && c<='9') return c-'0';
    if(c>='a' && c<='f') return c-'a'+10;
    if(c>='A' && c<='F') return c-'A'+10;
    return -1;
}
bool wifi_decode_ssid(const char *s,wifi_network_t *n)
{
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
    return true;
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
        n.supported=named && (strstr(fields[3],"[WPA2-PSK-CCMP]")!=NULL ||
                    strstr(fields[3],"[WPA2-PSK+SAE-CCMP]")!=NULL);
        unsigned i;
        for(i=0;i<state->count;++i)
            if(!strcmp(n.hex,state->networks[i].hex) && n.supported==state->networks[i].supported &&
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
bool wifi_config(char *out,size_t size,const wifi_network_t *n,const char *p)
{
    if(!n || !n->supported || !wifi_password_valid(p)) return false;
    size_t len=strlen(n->hex);
    if(!len || len>64 || len%2) return false;
    for(size_t i=0;i<len;++i) if(hexval(n->hex[i])<0) return false;
    char escaped[127]; unsigned j=0;
    for(unsigned i=0;p[i];++i) { if(p[i]=='"' || p[i]=='\\') escaped[j++]='\\'; escaped[j++]=p[i]; }
    escaped[j]=0;
    int count=snprintf(out,size,"ctrl_interface=/run/radio4g-wifi/ctrl\nupdate_config=0\nnetwork={\nssid=%s\npsk=\"%s\"\nkey_mgmt=WPA-PSK\nproto=RSN\npairwise=CCMP\ngroup=CCMP\n}\n",n->hex,escaped);
    volatile char *wipe=escaped; for(size_t i=0;i<sizeof(escaped);++i) wipe[i]=0;
    return count>=0 && (size_t)count<size;
}
