#include "src/services/protocols/t4b_frame.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do { if(!(x)) { fprintf(stderr,"frame failure line %d\n",__LINE__); exit(1); } } while(0)
int main(void)
{
    t4b_parser_t parser={0}; t4b_frame_t result={0};
    t4b_frame_t input={.type=1,.message=0,.serial=37,.length=5,
                       .payload={1,0,1,0x57,0x5c}};
    uint8_t bytes[T4B_FRAME_MAX];
    size_t n=t4b_encode(bytes,sizeof(bytes),&input);
    CHECK(n==12 && bytes[0]==0xfe && bytes[11]==0xfd);
    CHECK(!t4b_feed(&parser,0x42,&result));
    for(size_t i=0;i<n;++i) CHECK(t4b_feed(&parser,bytes[i],&result)==(i==n-1));
    CHECK(result.length==5 && memcmp(result.payload,input.payload,5)==0);
    CHECK(t4b_matches(&result,37,1,0));
    CHECK(!t4b_matches(&result,36,1,0) && !t4b_matches(&result,37,0,1));
    input.length=512; memset(input.payload,0xfe,512);
    n=t4b_encode(bytes,sizeof(bytes),&input); CHECK(n==519);
    for(size_t i=0;i<n;++i) CHECK(t4b_feed(&parser,bytes[i],&result)==(i==n-1));
    CHECK(result.length==512);
    input.length=513; CHECK(t4b_encode(bytes,sizeof(bytes),&input)==0);
    const uint8_t invalid[]={0xfe,1,0,0,0xff,0xff,0,0};
    for(size_t i=0;i<sizeof(invalid);++i) CHECK(!t4b_feed(&parser,invalid[i],&result));
    input.length=0; n=t4b_encode(bytes,sizeof(bytes),&input);
    for(size_t i=0;i<n;++i) CHECK(t4b_feed(&parser,bytes[i],&result)==(i==n-1));
    CHECK(parser.used==0);
    puts("PASS T4B framing: fragmented input, noise, bounds and correlation");
    return 0;
}
