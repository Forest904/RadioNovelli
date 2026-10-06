#define _GNU_SOURCE
#include "platform/bt_output.h"
#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
static void delay(void) { const struct timespec t={0,100000000}; nanosleep(&t,NULL); }
int main(int argc,char **argv)
{
    if(argc>1) {
        assert(argc==13 && !strcmp(argv[1],"-q") && !strcmp(argv[2],"-D") &&
            !strcmp(argv[3],"bluealsa:DEV=F0:D3:1F:3D:29:F7,PROFILE=a2dp") &&
            !strcmp(argv[4],"-t") && !strcmp(argv[5],"raw") &&
            !strcmp(argv[6],"-f") && !strcmp(argv[7],"S16_LE") &&
            !strcmp(argv[8],"-c") && !strcmp(argv[9],"2") &&
            !strcmp(argv[10],"-r") &&
            (!strcmp(argv[11],"44100") || !strcmp(argv[11],"48000")) &&
            !strcmp(argv[12],"-"));
        int fd=open(getenv("RADIO_BT_TEST_FILE"),O_WRONLY|O_APPEND);
        assert(fd>=0);
        unsigned char data[256]; ssize_t n;
        while((n=read(0,data,sizeof(data)))>0) assert(write(fd,data,(size_t)n)==n);
        close(fd); return 0;
    }
    char path[]="/tmp/radio-bt-output-XXXXXX";
    int fd=mkstemp(path); assert(fd>=0); close(fd);
    assert(!setenv("RADIO_BT_TEST_FILE",path,1));
    char address[18]; bt_output_publish("F0:D3:1F:3D:29:F7");
    assert(bt_output_target(address) && !strcmp(address,"F0:D3:1F:3D:29:F7"));
    bt_output_publish("invalid"); assert(!bt_output_target(address));
    int16_t samples[8]={32767,-32768,10000,-10000,0,0,1,-1};
    for(unsigned rate=44100;rate<=48000;rate+=3900) {
        bt_output_t b; assert(bt_output_open(&b,"F0:D3:1F:3D:29:F7",rate));
        for(unsigned i=0;i<100 && bt_output_write(&b,samples,4,50,false)==0;++i) delay();
        assert(bt_output_write(&b,samples,4,100,true)==4);
        delay();
        assert(bt_output_close(&b));
    }
    fd=open(path,O_RDONLY); assert(fd>=0);
    int16_t result[32]; assert(read(fd,result,sizeof(result))==(ssize_t)sizeof(result));
    assert(result[0]==16383 && result[1]==-16384 && result[2]==5000 && result[3]==-5000);
    for(unsigned i=8;i<16;++i) assert(result[i]==0);
    assert(result[16]==16383 && result[17]==-16384);
    for(unsigned i=24;i<32;++i) assert(result[i]==0);
    close(fd); unlink(path);
    puts("BT_OUTPUT_TEST_OK rates=44100,48000 attenuation=50 device=explicit");
    return 0;
}
