#include "src/services/protocols/t4b_transaction.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if(!(x)) { fprintf(stderr,"transaction failure line %d\n",__LINE__); exit(1); } } while(0)
static void deliver(t4b_transaction_t *t,t4b_frame_t f,uint32_t now)
{
    uint8_t bytes[T4B_FRAME_MAX]; size_t n=t4b_encode(bytes,sizeof(bytes),&f);
    for(size_t i=0;i<n;++i) t4b_receive(t,bytes+i,1,now);
}
int main(void)
{
    t4b_transaction_t t={0}; uint8_t output[T4B_FRAME_MAX];
    t4b_frame_t command={.type=1,.message=0x22,.length=1,.payload={2}};
    CHECK(t4b_begin(&t,&command,0,1,0,0,0,100,output,sizeof(output))==8);
    CHECK(!t4b_begin(&t,&command,0,1,0,0,0,100,output,sizeof(output)));
    deliver(&t,(t4b_frame_t){.type=0,.message=1,.serial=99},1);
    CHECK(t.status==T4B_WAITING);
    deliver(&t,(t4b_frame_t){.type=1,.message=1,.serial=t.serial},2);
    CHECK(t.status==T4B_WAITING);
    deliver(&t,(t4b_frame_t){.type=0,.message=1,.serial=t.serial},3);
    CHECK(t.status==T4B_DONE);
    CHECK(t4b_begin(&t,&command,0,1,0,0,UINT32_MAX-20,50,output,sizeof(output)));
    t4b_tick(&t,28); CHECK(t.status==T4B_WAITING);
    t4b_tick(&t,29); CHECK(t.status==T4B_TIMEOUT && t.parser.used==0);
    CHECK(t4b_begin(&t,&command,0,1,0,0,100,50,output,sizeof(output)));
    deliver(&t,(t4b_frame_t){.type=0,.message=2,.serial=t.serial,.length=1,.payload={0xf8}},101);
    CHECK(t.status==T4B_NAK);
    CHECK(t4b_begin(&t,&command,0,1,0,0,200,50,output,sizeof(output)));
    uint8_t old=t.serial;
    t4b_cancel(&t); CHECK(t.status==T4B_IDLE);
    CHECK(t4b_begin(&t,&command,0,1,0,0,201,50,output,sizeof(output)));
    deliver(&t,(t4b_frame_t){.type=0,.message=1,.serial=old},202);
    CHECK(t.status==T4B_WAITING);
    deliver(&t,(t4b_frame_t){.type=0,.message=1,.serial=t.serial},251);
    CHECK(t.status==T4B_TIMEOUT);
    puts("PASS T4B transactions: correlation, NAK, deadline, wrap and cancellation");
    return 0;
}
