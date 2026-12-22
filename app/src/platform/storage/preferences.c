#include "src/platform/storage/record.h"
#include "src/platform/storage/eq_v1.h"
#include <stdio.h>
#include <string.h>

void radio_preferences_default(radio_preferences_t *v)
{ *v=(radio_preferences_t){.volume=33,.brightness=80,.timeout_seconds=60,.timezone=0}; }
static bool decode_eq(eq_preferences_t *eq)
{
    if(eq->route>3) return false;
    for(unsigned i=0;i<EQ_OUTPUT_COUNT;++i)
        for(unsigned j=0;j<EQ_BANDS;++j)
            if(!eq_v1_decode(eq->curve[i].db[j],&eq->curve[i].db[j])) return false;
    return true;
}
_Static_assert(sizeof(eq_preferences_t)==16,"fixed width equalizer record");
static bool preferences_valid(const radio_preferences_t *v)
{
    return v->volume<=100 && (v->brightness==0 || (v->brightness>=80 && v->brightness<=100 && v->brightness%10==0)) &&
        (v->timeout_seconds==30 || v->timeout_seconds==60 || v->timeout_seconds==120 || v->timeout_seconds==300) &&
        v->timezone<=1 && (!v->last_fm_khz || (v->last_fm_khz>=87500 && v->last_fm_khz<=108000)) &&
        v->page<=4 && v->radio_tab<=3 && v->music_tab<=4 && v->focus_fm<=100;
}
persist_read_status_t radio_preferences_load_status(const char *directory,radio_preferences_t *v)
{
    unsigned char data[36];
    static const char *names[]={"preferences.v1","preferences.v1.previous"};
    persist_read_status_t primary=PERSIST_READ_MISSING;
    for(unsigned generation=0;generation<2;++generation) {
        persist_read_status_t status=persist_record_read(directory,names[generation],data,sizeof(data));
        if(!generation) primary=status;
        if(status==PERSIST_READ_FUTURE || status==PERSIST_READ_FOREIGN || status==PERSIST_READ_IO)
            return status;
        if(status!=PERSIST_READ_VALID) continue;
        radio_preferences_t copy={0}; unsigned *fields[]={&copy.volume,&copy.brightness,&copy.timeout_seconds,
            &copy.timezone,&copy.last_fm_khz,&copy.page,&copy.radio_tab,&copy.music_tab,&copy.focus_fm};
        for(unsigned i=0;i<9;++i) *fields[i]=get32(data+i*4);
        if(preferences_valid(&copy)) {
            eq_preferences_t eq={0};
            persist_read_status_t eq_status=persist_record_read(directory,"equalizer.v1",(unsigned char *)&eq,sizeof(eq));
            if(eq_status==PERSIST_READ_VALID && decode_eq(&eq)) copy.eq=eq;
            else if(eq_status==PERSIST_READ_CORRUPT || eq_status==PERSIST_READ_VALID) {
                if(persist_record_read(directory,"equalizer.v1.previous",(unsigned char *)&eq,sizeof(eq))==PERSIST_READ_VALID &&
                   decode_eq(&eq)) copy.eq=eq;
            }
            *v=copy;
            return generation?PERSIST_READ_PREVIOUS:PERSIST_READ_VALID;
        }
        if(!generation) primary=PERSIST_READ_CORRUPT;
    }
    return primary;
}
bool radio_preferences_load(const char *directory,radio_preferences_t *v)
{
    persist_read_status_t result=radio_preferences_load_status(directory,v);
    return result==PERSIST_READ_VALID || result==PERSIST_READ_PREVIOUS;
}
persist_record_result_t radio_preferences_save_main(const char *directory,const radio_preferences_t *v)
{
    if(!preferences_valid(v)) return PERSIST_RECORD_ABORTED;
    unsigned char data[36]; const unsigned fields[]={v->volume,v->brightness,v->timeout_seconds,
        v->timezone,v->last_fm_khz,v->page,v->radio_tab,v->music_tab,v->focus_fm};
    for(unsigned i=0;i<9;++i) put32(data+i*4,fields[i]);
    return storage_write_record(directory,"preferences.v1",data,sizeof(data),true);
}
persist_record_result_t radio_preferences_save_eq(const char *directory,const eq_preferences_t *eq)
{
    eq_preferences_t checked=*eq;
    if(!decode_eq(&checked) || memcmp(&checked,eq,sizeof(checked))) return PERSIST_RECORD_ABORTED;
    eq_preferences_t old={0};
    persist_read_status_t status=persist_record_read(directory,"equalizer.v1",(unsigned char *)&old,sizeof(old));
    checked=old;
    if(status!=PERSIST_READ_MISSING && (status!=PERSIST_READ_VALID || !decode_eq(&checked))) return PERSIST_RECORD_ABORTED;
    return !memcmp(&old,eq,sizeof(old))?PERSIST_RECORD_UNCHANGED:
        storage_write_record(directory,"equalizer.v1",(const unsigned char *)eq,sizeof(*eq),true);
}
static bool network_valid(const radio_wifi_network_t *v)
{
    size_t n=strnlen(v->ssid_hex,sizeof(v->ssid_hex)),p=strnlen(v->password,sizeof(v->password));
    if(n<2 || n>64 || n%2 || p<8 || p>63) return false;
    for(size_t i=0;i<n;++i) if(!((v->ssid_hex[i]>='0' && v->ssid_hex[i]<='9') ||
        (v->ssid_hex[i]>='a' && v->ssid_hex[i]<='f'))) return false;
    for(size_t i=0;i<p;++i) if((unsigned char)v->password[i]<32 || (unsigned char)v->password[i]>126) return false;
    return true;
}
static bool secret_valid(const radio_wifi_secret_t *v)
{
    if(v->count>8 || (v->count && v->preferred>=v->count)) return false;
    for(uint32_t i=0;i<v->count;++i) {
        if(!network_valid(&v->networks[i])) return false;
        for(uint32_t j=0;j<i;++j) if(!strcmp(v->networks[i].ssid_hex,v->networks[j].ssid_hex)) return false;
    }
    return true;
}
persist_read_status_t radio_wifi_secret_load_status(const char *directory,radio_wifi_secret_t *v)
{
    radio_wifi_secret_t copy={0};
    /* A forgotten network must never reappear from a stale backup. */
    persist_read_status_t status=persist_record_read(directory,"wifi.v1",(unsigned char *)&copy,sizeof(copy));
    if(status!=PERSIST_READ_VALID) return status;
    if(!secret_valid(&copy)) return PERSIST_READ_CORRUPT;
    *v=copy; return PERSIST_READ_VALID;
}
bool radio_wifi_secret_load(const char *directory,radio_wifi_secret_t *v)
{ return radio_wifi_secret_load_status(directory,v)==PERSIST_READ_VALID; }
bool radio_wifi_secret_save(const char *directory,const radio_wifi_secret_t *v)
{
    return secret_valid(v) && persist_record_write(directory,"wifi.v1",(const unsigned char *)v,sizeof(*v),false);
}
bool radio_wifi_secret_put(radio_wifi_secret_t *v,const char *hex,const char *password)
{
    radio_wifi_network_t network={0};
    if(strlen(hex)>=sizeof(network.ssid_hex) || strlen(password)>=sizeof(network.password)) return false;
    snprintf(network.ssid_hex,sizeof(network.ssid_hex),"%s",hex);
    snprintf(network.password,sizeof(network.password),"%s",password);
    if(!network_valid(&network) || !secret_valid(v)) return false;
    uint32_t i=0;
    while(i<v->count && strcmp(v->networks[i].ssid_hex,hex)) ++i;
    if(i==v->count) {
        if(v->count==8) return false;
        ++v->count;
    }
    v->networks[i]=network; v->preferred=i; return true;
}
bool radio_wifi_secret_remove(radio_wifi_secret_t *v,const char *hex)
{
    if(!secret_valid(v)) return false;
    uint32_t i=0; while(i<v->count && strcmp(v->networks[i].ssid_hex,hex)) ++i;
    if(i==v->count) return false;
    for(uint32_t j=i+1;j<v->count;++j) v->networks[j-1]=v->networks[j];
    --v->count; memset(&v->networks[v->count],0,sizeof(v->networks[0]));
    v->preferred=v->count?0:0; return true;
}
