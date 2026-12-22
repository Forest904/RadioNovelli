#include "src/services/radio/fm_rds.h"
#include <string.h>
/* Keystone GetProgramName(FM): current programme sentinel and name mode. */
const uint8_t fm_program_name_request[5]={0xff,0xff,0xff,0xff,1};
bool t4b_text_decode(char *out,size_t capacity,const uint8_t *data,size_t size)
{
    size_t used=0;
    if(!data || size<2 || size%2) return false;
    for(size_t i=0;i<size;i+=2) {
        unsigned c=((unsigned)data[i]<<8)|data[i+1];
        if(!c) {
            for(size_t j=i;j<size;++j) if(data[j]) return false;
            while(used && out[used-1]==' ') --used;
            out[used]=0; return true;
        }
        /* T4B radio strings use BMP characters; reject malformed UTF-16. */
        if(c>=0xd800 && c<=0xdfff) return false;
        if(c<32 || (c>=127 && c<160)) c=' ';
        size_t bytes=c<128?1:c<2048?2:3;
        if(used+bytes>=capacity) return false;
        if(bytes==3) out[used++]=(char)(0xe0|(c>>12));
        if(bytes>=2) out[used++]=(char)((bytes==2?0xc0:0x80)|((c>>6)&(bytes==2?31:63)));
        out[used++]=(char)(bytes==1?c:0x80|(c&63));
    }
    return false;
}
bool fm_rds_observe(fm_rds_t *out,unsigned expected,unsigned before,
    unsigned after,uint16_t pi_before,uint16_t pi_after,
    const uint8_t *name,size_t name_size,const uint8_t *text,size_t text_size)
{
    memset(out,0,sizeof(*out));
    if(!expected || before!=expected || after!=expected || !pi_before ||
       pi_before==0xffff || pi_before!=pi_after) return false;
    fm_rds_t result={0};
    if(!t4b_text_decode(result.name,sizeof(result.name),name,name_size) || !result.name[0]) return false;
    /* RadioText is optional and changes independently of the station name. */
    if(!t4b_text_decode(result.text,sizeof(result.text),text,text_size)) result.text[0]=0;
    result.frequency=expected; result.pi=pi_before; result.valid=true;
    *out=result; return true;
}
