#include "src/services/catalogs/web_catalog.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#define PARSE(s) web_catalog_parse(&c,(const unsigned char *)(s),strlen(s))
int main(void)
{
    web_catalog_t c;
    PARSE(""); assert(c.status==WEB_ABSENT); web_catalog_close(&c);
    PARSE("bad\n"); assert(c.status==WEB_INVALID); web_catalog_close(&c);
    PARSE("RADIO4G-WEB-1\n"); assert(c.status==WEB_EMPTY); web_catalog_close(&c);
    PARSE("RADIO4G-WEB-1\nid\tName\thttps://example.com/a\t\t\t1\t1\n"
          "id\tDuplicate ID\thttps://example.com/b\t\t\t0\t0\n"
          "id2\tDuplicate URL\thttps://example.com/a\t\t\t1\t0\n"
          "id3\tBad URL\tfile:///a\t\t\t1\t0\n"
          "id4\t\thttps://example.com/c\t\t\t1\t0\n"
          "id5\tOther\thttps://example.com/d\tLazio\t\t0\t0\n");
    assert(c.status==WEB_READY && c.count==2 && c.roma_count==1 && c.skipped==4);
    assert(!web_catalog_at(&c,true,1) && !web_catalog_select(&c,false,2));
    assert(web_catalog_select(&c,true,0) && c.selected==0 && c.has_selection);
    assert(web_catalog_select(&c,false,1) && c.selected==1);
    web_catalog_close(&c);
    PARSE("RADIO4G-WEB-1\nid\tbad\n"); assert(c.status==WEB_INVALID); web_catalog_close(&c);
    PARSE("RADIO4G-WEB-1\nid\tName\thttps://example.com/a\t\t\t1\t1");
    assert(c.status==WEB_INVALID); web_catalog_close(&c);
    web_catalog_open(&c,"/nonexistent/radio4g-catalog"); assert(c.status==WEB_ABSENT); web_catalog_close(&c);
    web_catalog_open(&c,NULL);
    assert(c.status==WEB_READY && c.count>1000 && c.roma_count==2);
    for(unsigned i=0;i<c.count;++i) assert(web_catalog_at(&c,false,i));
    assert(web_catalog_select(&c,false,c.count-1));
    printf("PASS full catalog: %u stations, %u Roma; no stream opened\n",c.count,c.roma_count);
    web_catalog_close(&c);
    PARSE("RADIO4G-WEB-1\n\xff\n"); assert(c.status==WEB_INVALID); web_catalog_close(&c);
    char *large=malloc(1000000); assert(large);
    size_t used=(size_t)sprintf(large,"RADIO4G-WEB-1\n");
    for(unsigned i=0;i<WEB_MAX_STATIONS;++i)
        used+=(size_t)sprintf(large+used,"%u\tStation %u\thttps://example.com/%u\t\t\t0\t0\n",i,i,i);
    web_catalog_parse(&c,(unsigned char *)large,used);
    assert(c.count==WEB_MAX_STATIONS && c.status==WEB_READY);
    web_catalog_close(&c);
    used+=(size_t)sprintf(large+used,"extra\tStation\thttps://example.com/extra\t\t\t0\t0\n");
    web_catalog_parse(&c,(unsigned char *)large,used);
    assert(c.status==WEB_INVALID); web_catalog_close(&c); free(large);
    return 0;
}
