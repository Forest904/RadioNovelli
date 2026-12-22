#include "src/core/connectivity/cellular.h"
#include <string.h>
bool cellular_action_available(const cellular_state_t *s,cellular_action_t a)
{
    if(!s) return false;
    if(s->busy) return a==CELL_CANCEL;
    switch(a) {
    case CELL_ENABLE: return s->phase==CELL_WIFI || s->phase==CELL_OFF || s->phase==CELL_ERROR;
    case CELL_CONNECT: return s->phase==CELL_REGISTERED && s->apn_set;
    case CELL_DISABLE: return !s->wifi_selected && s->phase!=CELL_OFF;
    case CELL_USE_WIFI: return !s->wifi_selected || s->phase==CELL_FAULT;
    case CELL_SET_APN: return s->phase!=CELL_ONLINE && s->phase!=CELL_FAULT;
    case CELL_SUBMIT_PIN: return s->phase==CELL_PIN;
    case CELL_REFRESH: return s->phase==CELL_ONLINE;
    case CELL_CANCEL: return false;
    }
    return false;
}
bool cellular_apn_valid(const char *s)
{
    if(!s || !*s || strlen(s)>100) return false;
    for(;*s;++s) if(!((*s>='a'&&*s<='z')||(*s>='A'&&*s<='Z')||
        (*s>='0'&&*s<='9')||*s=='.'||*s=='-')) return false;
    return true;
}
bool cellular_pin_valid(const char *s)
{
    if(!s || strlen(s)<4 || strlen(s)>8) return false;
    for(;*s;++s) if(*s<'0'||*s>'9') return false;
    return true;
}
