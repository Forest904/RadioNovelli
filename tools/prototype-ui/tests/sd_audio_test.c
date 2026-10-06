#define _GNU_SOURCE
#include "platform/sd_audio.h"
#include "platform/web_pcm.h"
#include "platform/board_port.h"
#include "services/sd_decode.h"
#include "services/mock_audio.h"
#include <assert.h>
#include <fcntl.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
static unsigned pins[BOARD_CONTROL_COUNT];
static atomic_uint frames,opens,closes;
bool board_request(board_control_t p,unsigned v) { pins[p]=v; return true; }
bool board_read(board_control_t p,unsigned *v) { *v=pins[p]; return true; }
bool web_pcm_open(unsigned rate) { assert(rate==48000); atomic_fetch_add(&opens,1); return true; }
bool web_pcm_route(void) { return true; }
bool web_pcm_volume(unsigned volume,bool muted) { (void)muted; assert(volume<=75); return true; }
int web_pcm_write(const int16_t *pcm,unsigned count) { (void)pcm; assert(count<=1024); atomic_fetch_add(&frames,count); usleep(1000); return (int)count; }
bool web_pcm_reset(void) { return true; }
bool web_pcm_close(void) { atomic_fetch_add(&closes,1); return true; }
void fm_scan_cancel(fm_scan_t *s) { (void)s; }
void fm_scan_poll(fm_scan_t *s) { (void)s; }
static uint32_t tick(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return (uint32_t)((uint64_t)t.tv_sec*1000+t.tv_nsec/1000000); }
static void pump(player_t *p,unsigned ms) { uint32_t began=tick(); do { player_poll(p,tick()); usleep(1000); } while(tick()-began<ms); }
static void wait_status(player_t *p,player_status_t status,unsigned limit)
{ uint32_t began=tick(); while(p->status!=status && tick()-began<limit) pump(p,5); if(p->status!=status) fprintf(stderr,"status=%u expected=%u error=%u\n",p->status,status,p->error); assert(p->status==status); }
int main(int argc,char **argv)
{
    if(argc==4 && !strcmp(argv[1],"--sd-decode")) return sd_decode(atoi(argv[2]),strtoull(argv[3],NULL,10));
    assert(argc==2);
    static sd_catalog_t catalog; pthread_mutex_init(&catalog.lock,NULL); atomic_init(&catalog.leases,0);
    catalog.root_fd=open(argv[1],O_RDONLY|O_DIRECTORY); assert(catalog.root_fd>=0);
    catalog.snapshot=(sd_snapshot_t){.state=SD_READY,.count=3,.generation=1,.mounted=true};
    strcpy(catalog.items[0].path,"01-controlli/01-WAV-30s.wav");
    strcpy(catalog.items[1].path,"01-controlli/02-MP3-CBR-30s.mp3");
    strcpy(catalog.items[2].path,"99-fine/zz-fine-elenco.wav");
    mock_audio_t mock; sd_audio_t sd; player_t player;
    player_init(&player,sd_audio_port(&sd,mock_audio_port(&mock),&catalog,NULL));
    assert(player_request(&player,RADIO_SD,sd_item_request(catalog.snapshot.generation,0),tick())); wait_status(&player,PLAYER_PLAYING,6000);
    assert(sd_audio_command(&sd,CD_CMD_PAUSE)); pump(&player,80); assert(sd_audio_snapshot(&sd).paused);
    unsigned before=atomic_load(&frames); pump(&player,80); assert(atomic_load(&frames)==before);
    assert(sd_audio_command(&sd,CD_CMD_RESUME)); pump(&player,200); assert(!sd_audio_snapshot(&sd).paused && atomic_load(&frames)>before);
    assert(sd_audio_command(&sd,CD_CMD_SEEK_FORWARD)); pump(&player,150); assert(sd_audio_snapshot(&sd).elapsed>=10);
    assert(sd_audio_command(&sd,CD_CMD_SEEK_BACK)); pump(&player,150); assert(sd_audio_snapshot(&sd).elapsed<10);
    assert(sd_audio_command(&sd,CD_CMD_NEXT)); pump(&player,150); assert(sd_audio_snapshot(&sd).item==1);
    assert(sd_audio_command(&sd,CD_CMD_PREVIOUS)); pump(&player,150); assert(sd_audio_snapshot(&sd).item==0);
    assert(sd_audio_command(&sd,CD_CMD_REPEAT)); pump(&player,50); assert(sd_audio_snapshot(&sd).repeat);
    assert(sd_audio_command(&sd,CD_CMD_SHUFFLE)); pump(&player,50); assert(sd_audio_snapshot(&sd).shuffle);
    sd_audio_controls(&sd,100,true); pump(&player,20); sd_audio_controls(&sd,33,false);
    /* Every upstream source must wait for SD release, through the actual player. */
    for(radio_source_t source=RADIO_FM;source<=RADIO_CD;source++) {
        if(source==RADIO_DAB) continue;
        assert(player_request(&player,source,0,tick())); wait_status(&player,PLAYER_PLAYING,3000);
        assert(!atomic_load(&catalog.leases) && atomic_load(&opens)==atomic_load(&closes));
        assert(player_request(&player,RADIO_SD,sd_item_request(catalog.snapshot.generation,0),tick())); wait_status(&player,PLAYER_PLAYING,6000);
    }
    pthread_mutex_lock(&catalog.lock); ++catalog.snapshot.generation; catalog.snapshot.state=SD_ABSENT; pthread_mutex_unlock(&catalog.lock);
    wait_status(&player,PLAYER_ERROR,3000); assert(!player.owned && !atomic_load(&catalog.leases));
    pthread_mutex_lock(&catalog.lock); catalog.snapshot.state=SD_READY; pthread_mutex_unlock(&catalog.lock);
    pthread_mutex_lock(&sd.lock); sd.snapshot.repeat=sd.snapshot.shuffle=false; pthread_mutex_unlock(&sd.lock);
    assert(player_request(&player,RADIO_SD,sd_item_request(catalog.snapshot.generation,2),tick())); wait_status(&player,PLAYER_STOPPED,10000);
    strcpy(catalog.items[0].path,"04-omonimi/primo/uguale.wav");
    strcpy(catalog.items[1].path,"04-omonimi/secondo/uguale.wav");
    pthread_mutex_lock(&sd.lock); sd.snapshot.repeat=true; pthread_mutex_unlock(&sd.lock);
    assert(player_request(&player,RADIO_SD,sd_item_request(catalog.snapshot.generation,0),tick()));
    wait_status(&player,PLAYER_PLAYING,6000); before=atomic_load(&frames);
    uint32_t repeated_at=tick();
    while(atomic_load(&frames)-before<=144000*2 && tick()-repeated_at<8000) {
        pump(&player,5); assert(player.status==PLAYER_PLAYING && sd_audio_snapshot(&sd).item==0);
    }
    assert(player.status==PLAYER_PLAYING && sd_audio_snapshot(&sd).item==0 && atomic_load(&frames)-before>144000*2);
    player_stop(&player,tick()); wait_status(&player,PLAYER_STOPPED,3000);
    pthread_mutex_lock(&sd.lock); sd.snapshot.repeat=false; sd.snapshot.shuffle=true; pthread_mutex_unlock(&sd.lock);
    assert(player_request(&player,RADIO_SD,sd_item_request(catalog.snapshot.generation,0),tick()));
    wait_status(&player,PLAYER_PLAYING,6000);
    unsigned seen=1,last=0; uint32_t began=tick();
    while(player.status==PLAYER_PLAYING && tick()-began<5000) {
        pump(&player,5); unsigned item=sd_audio_snapshot(&sd).item;
        if(item!=last) { assert(!(seen&(1u<<item))); seen|=1u<<item; last=item; }
    }
    wait_status(&player,PLAYER_STOPPED,1000); assert(seen==7);
    pthread_mutex_lock(&sd.lock); sd.snapshot.shuffle=false; pthread_mutex_unlock(&sd.lock);
    strcpy(catalog.items[0].path,"05-errori/corrotto.wav");
    assert(player_request(&player,RADIO_SD,sd_item_request(catalog.snapshot.generation,0),tick())); wait_status(&player,PLAYER_ERROR,3000);
    assert(!player.owned && sd_audio_close(&sd));
    /* A selection queued before removal cannot play the replacement card. */
    unsigned stale=sd_item_request(catalog.snapshot.generation-1,1);
    assert(!player_request(&player,RADIO_SD,stale,tick()));
    assert(!player.owned && player.status==PLAYER_ERROR);
    assert(pins[BOARD_AMP_UNMUTE]==0 && pins[BOARD_AMP_POWER]==0 && pins[BOARD_AMP_FAULT]==1);
    assert(atomic_load(&opens)==atomic_load(&closes) && !atomic_load(&catalog.leases)); close(catalog.root_fd);
    puts("SD_AUDIO_PASS controls, PCM, transitions FM/Web/CD, removal, reinsertion, EOF, corrupt file, safe release");
}
