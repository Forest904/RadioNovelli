#define _GNU_SOURCE
#include "src/platform/audio/bt_output.h"
#include "src/core/system/controls.h"
#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
static controls_t knob_controls;
static player_t knob_player;
static void knob(void *context,input_action_t action,int value,uint32_t now)
{ (void)context; controls_apply(&knob_controls,&knob_player,action,value,now); }
static void delay(void) { const struct timespec t={0,100000000}; nanosleep(&t,NULL); }
int main(int argc,char **argv)
{
    if(argc>1) {
        assert(argc==13 && !strcmp(argv[1],"-q") && !strcmp(argv[2],"-D") &&
            !strcmp(argv[3],"bluealsa:DEV=F0:D3:1F:3D:29:F7,PROFILE=a2dp,VOL=100,SOFTVOL=yes") &&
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
        controls_init(&knob_controls); input_t input; input_init(&input,knob,NULL);
        input_rotate(&input,INPUT_RIGHT,25,0); assert(knob_controls.volume==50);
        bt_output_t b={.fd=-1}; assert(bt_output_open(&b,"F0:D3:1F:3D:29:F7",rate));
        for(unsigned i=0;i<100 && bt_output_write(&b,samples,4,knob_controls.volume,knob_controls.muted)==0;++i) delay();
        input_rotate(&input,INPUT_RIGHT,-25,1); assert(knob_controls.volume==25);
        assert(bt_output_write(&b,samples,4,knob_controls.volume,knob_controls.muted)==4);
        input_key(&input,INPUT_MUTE_KEY,true,2); input_key(&input,INPUT_MUTE_KEY,false,3);
        assert(bt_output_write(&b,samples,4,knob_controls.volume,knob_controls.muted)==4);
        input_rotate(&input,INPUT_RIGHT,-25,4);
        assert(knob_controls.muted && !knob_controls.volume);
        input_key(&input,INPUT_MUTE_KEY,true,5); input_key(&input,INPUT_MUTE_KEY,false,6);
        assert(!knob_controls.muted && !knob_controls.volume);
        assert(bt_output_write(&b,samples,4,0,false)==4);
        input_rotate(&input,INPUT_RIGHT,75,7);
        assert(knob_controls.volume==75);
        assert(bt_output_write(&b,samples,4,75,false)==4);
        assert(bt_output_write(&b,samples,4,100,false)==4);
        delay();
        assert(bt_output_close(&b));
    }
    fd=open(path,O_RDONLY); assert(fd>=0);
    int16_t result[96]; assert(read(fd,result,sizeof(result))==(ssize_t)sizeof(result));
    const int percent[]={50,25,0,0,75,100};
    for(unsigned rate=0;rate<2;++rate)
        for(unsigned block=0;block<6;++block)
            for(unsigned i=0;i<8;++i)
                assert(result[rate*48+block*8+i]==samples[i]*percent[block]/100);
    close(fd); unlink(path);
    puts("BT_OUTPUT_TEST_OK rates=44100,48000 attenuation=50 device=explicit");
    return 0;
}
