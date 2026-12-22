#include "src/services/protocols/t4b_frame.h"
#include <string.h>
size_t t4b_encode(uint8_t *out,size_t capacity,const t4b_frame_t *f)
{
    if(f->length>T4B_PAYLOAD_MAX || capacity<f->length+7) return 0;
    out[0]=0xfe; out[1]=f->type; out[2]=f->message; out[3]=f->serial;
    out[4]=(uint8_t)(f->length>>8); out[5]=(uint8_t)f->length;
    memcpy(out+6,f->payload,f->length); out[6+f->length]=0xfd;
    return f->length+7;
}
static void discard(t4b_parser_t *p,size_t count)
{
    p->used-=count; memmove(p->bytes,p->bytes+count,p->used);
}
bool t4b_feed(t4b_parser_t *p,uint8_t byte,t4b_frame_t *f)
{
    if(p->used==sizeof(p->bytes)) discard(p,1);
    p->bytes[p->used++]=byte;
    while(p->used) {
        if(p->bytes[0]!=0xfe) { discard(p,1); continue; }
        if(p->used<6) return false;
        size_t length=((size_t)p->bytes[4]<<8)|p->bytes[5];
        if(length>T4B_PAYLOAD_MAX) { discard(p,1); continue; }
        if(p->used<length+7) return false;
        if(p->bytes[length+6]!=0xfd) { discard(p,1); continue; }
        f->type=p->bytes[1]; f->message=p->bytes[2]; f->serial=p->bytes[3];
        f->length=length; memcpy(f->payload,p->bytes+6,length);
        discard(p,length+7); return true;
    }
    return false;
}
bool t4b_matches(const t4b_frame_t *f,uint8_t serial,uint8_t type,uint8_t message)
{
    return f->serial==serial && f->type==type && f->message==message;
}
