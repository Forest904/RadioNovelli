#include "src/services/radio/fm_rds.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do { if(!(x)) { fprintf(stderr,"RDS failure %d\n",__LINE__); exit(1); } } while(0)
int main(void)
{
    const uint8_t name[]={0,'R',0,'a',0,'d',0,'i',0,'o',0,'1',0,0};
    const uint8_t text[]={0,'R',0,'A',0,'I',0,' ',0,0};
    fm_rds_t r;
    CHECK(fm_rds_observe(&r,87600,87600,87600,0x5201,0x5201,name,sizeof(name),text,sizeof(text)));
    CHECK(r.valid && !strcmp(r.name,"Radio1") && !strcmp(r.text,"RAI"));
    CHECK(!fm_rds_observe(&r,87900,87600,87900,0x5201,0x5201,name,sizeof(name),text,sizeof(text)));
    CHECK(!r.valid && !r.pi && !r.name[0]);
    CHECK(!fm_rds_observe(&r,87600,87600,87600,0x5201,0x5202,name,sizeof(name),text,sizeof(text)));
    CHECK(!fm_rds_observe(&r,87600,87600,87600,0,0,name,sizeof(name),text,sizeof(text)));
    CHECK(!fm_rds_observe(&r,87600,87600,87600,0xffff,0xffff,name,sizeof(name),text,sizeof(text)));
    CHECK(!fm_rds_observe(&r,87600,87600,87600,1,1,name,sizeof(name)-1,text,sizeof(text)));
    const uint8_t bad[]={0xd8,0,0,0};
    CHECK(fm_rds_observe(&r,87600,87600,87600,1,1,name,sizeof(name),NULL,0));
    CHECK(r.valid && !r.text[0]);
    CHECK(fm_rds_observe(&r,87600,87600,87600,1,1,name,sizeof(name),bad,sizeof(bad)));
    CHECK(r.valid && !r.text[0]);
    CHECK(!fm_rds_observe(&r,87600,87600,87600,1,1,bad,sizeof(bad),text,sizeof(text)));
    const uint8_t empty[]={0,0};
    CHECK(!fm_rds_observe(&r,87600,87600,87600,1,1,empty,sizeof(empty),text,sizeof(text)));
    const uint8_t utf[]={0,0xe8,0x20,0xac,0,0};
    CHECK(fm_rds_observe(&r,87600,87600,87600,1,1,utf,sizeof(utf),text,sizeof(text)));
    CHECK(!strcmp(r.name,"\xc3\xa8\xe2\x82\xac"));
    puts("RDS same-tune and UTF-16 contract passed");
    return 0;
}
