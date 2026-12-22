#include "src/services/protocols/t4b_transaction.h"
#include <string.h>
static void observe(t4b_transaction_t *t,const char *kind,const t4b_frame_t *f)
{
    if(t->observer) t->observer(t->observer_context,kind,f?f->serial:t->serial,
        f?f->type:t->reply_type,f?f->message:t->reply_message,
        f?f->payload:NULL,f?f->length:0);
}
void t4b_cancel(t4b_transaction_t *t)
{
    t->status=T4B_IDLE;
    memset(&t->parser,0,sizeof(t->parser));
    memset(&t->reply,0,sizeof(t->reply));
}
size_t t4b_begin(t4b_transaction_t *t,const t4b_frame_t *command,
                 uint8_t type,uint8_t message,size_t minimum,size_t maximum,
                 uint32_t now,uint32_t timeout,uint8_t *output,size_t capacity)
{
    if(t->status==T4B_WAITING || minimum>maximum || maximum>T4B_PAYLOAD_MAX ||
       !timeout || timeout>INT32_MAX) return 0;
    t4b_frame_t request=*command;
    request.serial=t->next_serial;
    size_t length=t4b_encode(output,capacity,&request);
    if(!length) return 0;
    t4b_cancel(t);
    t->serial=t->next_serial++;
    t->reply_type=type; t->reply_message=message;
    t->minimum=minimum; t->maximum=maximum;
    t->since=now; t->timeout=timeout; t->status=T4B_WAITING;
    return length;
}
void t4b_tick(t4b_transaction_t *t,uint32_t now)
{
    if(t->status==T4B_WAITING && now-t->since>=t->timeout) {
        observe(t,"TIMEOUT",NULL);
        t->status=T4B_TIMEOUT;
        memset(&t->parser,0,sizeof(t->parser));
    }
}
void t4b_receive(t4b_transaction_t *t,const uint8_t *bytes,size_t length,uint32_t now)
{
    t4b_tick(t,now);
    size_t i=0;
    for(;i<length && t->status==T4B_WAITING;++i) {
        t4b_frame_t frame;
        if(!t4b_feed(&t->parser,bytes[i],&frame)) continue;
        if(frame.serial!=t->serial) { observe(t,"IGNORE_SERIAL",&frame); continue; }
        if(frame.type==0 && frame.message==2 && frame.length==1 && frame.payload[0]>=0xf8) {
            observe(t,"ACCEPT_NAK",&frame);
            t->reply=frame; t->status=T4B_NAK;
        } else if(t4b_matches(&frame,t->serial,t->reply_type,t->reply_message) &&
                  frame.length>=t->minimum && frame.length<=t->maximum) {
            observe(t,"ACCEPT_REPLY",&frame);
            t->reply=frame; t->status=T4B_DONE;
        } else observe(t,t4b_matches(&frame,t->serial,t->reply_type,t->reply_message)?
                       "IGNORE_LENGTH":"IGNORE_OPCODE",&frame);
    }
    if(i<length && t->observer) t->observer(t->observer_context,"UNCONSUMED_RX",
        t->serial,t->status,0,bytes+i,length-i);
}
