#include "core/cellular.h"
#include <string.h>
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
