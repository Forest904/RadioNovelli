#define _POSIX_C_SOURCE 200809L
#include "components/microphone/microphone.h"
#include "device_identity.h"
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
static volatile sig_atomic_t interrupted;
static void stop(int sig) { (void)sig; interrupted=1; }
static void wait_service(mic_service_t *m)
{
    unsigned revision=0;
    do {
        if(interrupted) mic_cancel(m);
        mic_snapshot_t s=mic_snapshot(m);
        if(s.revision!=revision) { printf("MIC_STATUS busy=%u state=%u elapsed=%u safe=%u message=%s\n",s.busy,s.state,s.elapsed,s.safe,s.message); revision=s.revision; fflush(stdout); }
        if(!s.busy) break;
        struct timespec t={0,10000000}; nanosleep(&t,NULL);
    } while(1);
}
int main(int argc,char **argv)
{
    if(argc==2 && !strcmp(argv[1],"--device-identity")) { puts(RADIO_DEVICE_IDENTITY); return 0; }
    if(argc==2 && !strcmp(argv[1],"--api")) { puts("radio4g-microphone-v1"); return 0; }
    if(argc==3 && !strcmp(argv[1],"inspect")) {
        mic_record_t r={0}; if(!mic_wav_read(argv[2],&r,NULL)) return 1;
        printf("format=S16_LE rate=48000 channels=2 frames=%u sha256=%s voice=UNVERIFIED\n",r.frames,r.hash);
        for(unsigned c=0;c<2;c++) printf("channel=%u dc=%.4f rms=%.4f ac=%.4f peak=%.0f clipped=%u\n",c,r.levels[c].dc,r.levels[c].rms,r.levels[c].ac,r.levels[c].peak,r.levels[c].clipped);
        return 0;
    }
    bool record=argc==5 && !strcmp(argv[1],"record"),play=argc==3 && !strcmp(argv[1],"play"),list=argc==2 && !strcmp(argv[1],"list");
    if(!record && !play && !list) { fputs("usage: radio4g-microphone list | record j18|j19|dual|jack 0|1 0|1 | play ID | inspect WAV\nRAM only; 10 seconds, gain raw 0/1, filter off/on. Stop app before CLI capture/play.\n",stderr); return 2; }
    if(!list && !access("/run/radio4g-ui.lock",F_OK)) { fputs("Stop the UI before CLI audio; UI lock present\n",stderr); return 1; }
    signal(SIGINT,stop); signal(SIGTERM,stop); signal(SIGHUP,stop);
    unsigned source=0,boost=0,filter=0,id=0;
    if(record) {
        source=!strcmp(argv[2],"j18")?0:!strcmp(argv[2],"j19")?1:!strcmp(argv[2],"dual")?2:!strcmp(argv[2],"jack")?3:4;
        if(source>3 || (strcmp(argv[3],"0") && strcmp(argv[3],"1")) || (strcmp(argv[4],"0") && strcmp(argv[4],"1"))) return 2;
        boost=(unsigned)(argv[3][0]-'0'); filter=(unsigned)(argv[4][0]-'0');
    }
    if(play) { char *end; unsigned long n=strtoul(argv[2],&end,10); if(*end || !n || n>999999) return 2; id=(unsigned)n; }
    mic_service_t *m=mic_start(false); if(!m) return 1;
    wait_service(m);
    bool started=list || (!interrupted && mic_command(m,record?MIC_RECORD:MIC_PLAY,source,boost,filter,id));
    if(started && !list) wait_service(m);
    mic_snapshot_t s=mic_snapshot(m);
    for(unsigned i=0;i<s.count;i++) printf("MIC_FILE id=%u name=%s sha256=%s\n",s.records[i].id,s.records[i].name,s.records[i].hash);
    bool safe=mic_close(m);
    return !started || !safe || s.state==MIC_ERROR?1:interrupted?130:0;
}
