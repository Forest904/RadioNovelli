#define _GNU_SOURCE
#include "src/core/system/time_policy.h"
#include <stdio.h>
#include <string.h>
#include <time.h>

bool time_auto_due(time_auto_t *s,uint64_t now_ms,bool online,int state)
{
    if(state==2) { s->next_ms=now_ms+12ULL*3600*1000; s->failures=0; return false; }
    if(!online || state==1 || now_ms<s->next_ms) return false;
    unsigned delay=60U << (s->failures<4?s->failures:4);
    if(delay>900) delay=900;
    s->next_ms=now_ms+(uint64_t)delay*1000;
    if(s->failures<4) s->failures++;
    return true;
}

bool time_parse_utc(const char *input,long long *epoch)
{
    int y,m,d,h,min; char tail;
    if(!input || strlen(input)!=16 || sscanf(input,"%4d-%2d-%2d %2d:%2d%c",&y,&m,&d,&h,&min,&tail)!=5 ||
       input[4]!='-' || input[7]!='-' || input[10]!=' ' || input[13]!=':' ||
       y<2020 || y>2099 || m<1 || m>12 || d<1 || d>31 || h>23 || min>59) return false;
    for(size_t i=0;i<16;i++) if(i!=4 && i!=7 && i!=10 && i!=13 && (input[i]<'0' || input[i]>'9')) return false;
    struct tm date={.tm_year=y-1900,.tm_mon=m-1,.tm_mday=d,.tm_hour=h,.tm_min=min};
    time_t value=timegm(&date);
    struct tm check;
    if(value<0 || !gmtime_r(&value,&check) || check.tm_year!=y-1900 || check.tm_mon!=m-1 ||
       check.tm_mday!=d || check.tm_hour!=h || check.tm_min!=min) return false;
    if(epoch) *epoch=(long long)value;
    return true;
}

int time_last_sunday(int year,int month)
{
    struct tm end={.tm_year=year-1900,.tm_mon=month-1,.tm_mday=31};
    time_t day=timegm(&end);
    gmtime_r(&day,&end);
    return 31-end.tm_wday;
}

bool time_parse_italy(const char *input,long long *epoch)
{
    long long local;
    if(!time_parse_utc(input,&local)) return false;
    time_t naive=(time_t)local; struct tm t; gmtime_r(&naive,&t);
    int year=t.tm_year+1900,month=t.tm_mon+1,day=t.tm_mday,hour=t.tm_hour;
    int offset=1;
    if(month>3 && month<10) offset=2;
    else if(month==3) {
        int change=time_last_sunday(year,3);
        if(day>change || (day==change && hour>=3)) offset=2;
        if(day==change && hour==2) return false;
    } else if(month==10) {
        int change=time_last_sunday(year,10);
        if(day<change || (day==change && hour<2)) offset=2;
        if(day==change && hour==2) return false;
    }
    if(epoch) *epoch=local-offset*3600LL;
    return true;
}
