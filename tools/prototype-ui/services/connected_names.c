#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>

static const struct { unsigned cp; unsigned char replacement[16]; } table[]={
#include "catalog-fold.inc"
};
static bool normalize(const char *text,unsigned char out[1024])
{
    const unsigned char *p=(const unsigned char *)text;
    size_t used=0;
    bool space=false;
    while(*p) {
        const unsigned char *start=p;
        uint32_t cp=*p++;
        unsigned tail=0;
        if(cp>=0xc2 && cp<=0xdf) { cp&=31; tail=1; }
        else if(cp>=0xe0 && cp<=0xef) { cp&=15; tail=2; }
        else if(cp>=0xf0 && cp<=0xf4) { cp&=7; tail=3; }
        else if(cp>=128) return false;
        for(unsigned i=0;i<tail;++i) {
            if((*p&0xc0)!=0x80) return false;
            cp=(cp<<6)|(*p++&63);
        }
        if((tail==2 && cp<0x800) || (tail==3 && cp<0x10000) || cp>0x10ffff ||
           (cp>=0xd800 && cp<=0xdfff)) return false;
        size_t low=0,high=sizeof(table)/sizeof(*table),bytes=(size_t)(p-start);
        while(low<high) {
            size_t mid=low+(high-low)/2;
            if(table[mid].cp<cp) low=mid+1; else high=mid;
        }
        if(low<sizeof(table)/sizeof(*table) && table[low].cp==cp) {
            start=table[low].replacement; bytes=strlen((const char *)start);
        }
        if(bytes==1 && *start==' ') { space=used!=0; continue; }
        if(used+space+bytes>=1024) return false;
        if(space) out[used++]=' ';
        space=false; memcpy(out+used,start,bytes); used+=bytes;
    }
    out[used]=0; return used!=0;
}
bool connected_name_equal(const char *left,const char *right)
{
    unsigned char a[1024],b[1024];
    return normalize(left,a) && normalize(right,b) && !strcmp((const char *)a,(const char *)b);
}
