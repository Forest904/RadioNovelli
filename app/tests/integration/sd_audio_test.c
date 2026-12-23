#define _GNU_SOURCE
#include "src/platform/audio/eq_settings.h"
#include "src/platform/media/sd_audio.h"
#include "src/platform/video/scanout.h"
bool video_scanout_save(video_scanout_t *s) { s->connector=1; return true; }
bool video_scanout_restore(const video_scanout_t *s) { return s->connector==1; }
#include "src/platform/media/local_video.h"
#include "src/platform/audio/web_audio.h"
#include "src/platform/audio/web_pcm.h"
#include "src/platform/linux/board_port.h"
#include "src/platform/audio/bt_output.h"
#include "src/services/media/sd_decode.h"
#include "src/services/media/web_decode.h"
#include "src/services/simulation/mock_audio.h"
#include "components/microphone/microphone.h"
#include "components/camera/client.h"
#include "components/browser/audio.h"
#include "components/browser/client.h"
#include <assert.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
static unsigned pins[BOARD_CONTROL_COUNT];
static atomic_uint frames,opens,closes;
int __wrap_chown(const char *path,uid_t owner,gid_t group)
{ (void)path; assert(owner==0 && group==490); return 0; }
bool mic_hardware(bool playback,unsigned source,unsigned boost,unsigned filter,
                  int16_t *samples,unsigned count,atomic_bool *cancel,
                  atomic_uint *volume,mic_progress_fn progress,void *context,bool *safe)
{
    (void)source;(void)boost;(void)filter;(void)volume;
    if(!playback) for(unsigned i=0;i<count*2;i++) samples[i]=(int16_t)(i%1024);
    mic_level_t levels[2]={{0}};
    progress(context,10,levels);
    *safe=!atomic_load(cancel);
    return *safe;
}
bool bt_output_target(char address[18]) { address[0]=0; return false; }
void bt_output_lock_target(const char *address) { (void)address; }
void bt_output_set_state(audio_output_state_t state) { (void)state; }
bool bt_output_open(bt_output_t *b,const char address[18],unsigned rate)
{ (void)b;(void)address;(void)rate; assert(0); return false; }
int bt_output_write(bt_output_t *b,const int16_t *samples,unsigned count,unsigned volume,bool muted)
{ (void)b;(void)samples;(void)count;(void)volume;(void)muted; assert(0); return -1; }
bool bt_output_close(bt_output_t *b) { (void)b; assert(0); return false; }
bool board_request(board_control_t p,unsigned v) { pins[p]=v; return true; }
bool board_read(board_control_t p,unsigned *v) { *v=pins[p]; return true; }
bool web_pcm_open(unsigned rate) { assert(rate==48000); atomic_fetch_add(&opens,1); return true; }
bool web_pcm_route(output_endpoint_t output) { (void)output; return true; }
bool web_pcm_volume(unsigned volume,bool muted) { (void)muted; assert(volume<=100); return true; }
int web_pcm_write(const int16_t *pcm,unsigned count) { (void)pcm; assert(count<=1024 && eq_settings_state()==EQ_RUNNING); atomic_fetch_add(&frames,count); usleep(1000); return (int)count; }
bool web_pcm_reset(void) { return true; }
bool web_pcm_close(void) { atomic_fetch_add(&closes,1); return true; }
void fm_scan_cancel(fm_scan_t *s) { (void)s; }
void fm_scan_poll(fm_scan_t *s) { (void)s; }
static uint32_t tick(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return (uint32_t)((uint64_t)t.tv_sec*1000+t.tv_nsec/1000000); }
static void pump(player_t *p,unsigned ms) { uint32_t began=tick(); do { player_poll(p,tick()); usleep(1000); } while(tick()-began<ms); }
static void wait_status(player_t *p,player_status_t status,unsigned limit)
{ uint32_t began=tick(); while(p->status!=status && tick()-began<limit) pump(p,5); if(p->status!=status) fprintf(stderr,"status=%u expected=%u error=%u\n",p->status,status,p->error); assert(p->status==status); }
static void wait_browser(browser_client_t *client,bool active)
{
    uint32_t began=tick();
    while(tick()-began<20000) {
        browser_client_poll(client,tick());
        free(client->retired_frame); client->retired_frame=NULL;
        if(active?client->frame!=NULL:!client->active) return;
        usleep(10000);
    }
    assert(0 && "browser client watchdog");
}
static unsigned entries(const char *path)
{
    DIR *directory=opendir(path); assert(directory);
    unsigned count=0;
    struct dirent *entry;
    while((entry=readdir(directory)))
        if(strcmp(entry->d_name,".") && strcmp(entry->d_name,"..")) ++count;
    assert(!closedir(directory)); return count;
}
int main(int argc,char **argv)
{
    if(argc==4 && !strcmp(argv[1],"--sd-decode")) return sd_decode(atoi(argv[2]),strtoull(argv[3],NULL,10));
    if(argc==3 && !strcmp(argv[1],"--web-decode")) return web_decode(argv[2]);
    if(argc==5 && !strcmp(argv[1],"--local-video")) {
        if(fcntl(atoi(argv[2]),F_GETFD)<0) return 2;
        const char *video_exit=getenv("RADIO_TEST_VIDEO_EXIT");
        if(video_exit) return atoi(video_exit);
        static const char prefix[]="{\"event\":\"file-";
        if(write(197,prefix,sizeof(prefix)-1)!=(ssize_t)sizeof(prefix)-1) return 2;
        usleep(12000);
        static const char tail[]="loaded\"}\n";
        if(write(197,tail,sizeof(tail)-1)!=(ssize_t)sizeof(tail)-1) return 2;
        if(getenv("RADIO_TEST_VIDEO_LOADED_ONLY")) return 0;
        static const char ready[]="{\"event\":\"playback-restart\"}\n";
        if(write(197,ready,sizeof(ready)-1)!=(ssize_t)sizeof(ready)-1) return 2;
        char command[256];
        ssize_t bytes;
        while((bytes=read(197,command,sizeof(command)))>0) {
            if(memmem(command,(size_t)bytes,"seek-percent",12)) return 2;
            if(memmem(command,(size_t)bytes,"quit",4)) break;
            unsigned id=0;
            if(sscanf(command,"{\"request_id\":%u,",&id)==1)
                dprintf(197,"{\"request_id\":%u,\"error\":\"success\"}\n",id);
        }
        return 0;
    }
    assert(argc==3);
    eq_preferences_t settings={0};
    settings.curve[EQ_INTERNAL].db[2]=-3;
    settings.curve[EQ_BLUETOOTH].db[0]=2;
    eq_settings_publish(settings);
    unsigned fd_baseline=entries("/proc/self/fd");
    unsigned thread_baseline=entries("/proc/self/task");
    static sd_catalog_t catalog; pthread_mutex_init(&catalog.lock,NULL); atomic_init(&catalog.leases,0);
    catalog.root_fd=open(argv[1],O_RDONLY|O_DIRECTORY); assert(catalog.root_fd>=0);
    catalog.snapshot=(sd_snapshot_t){.state=SD_READY,.count=3,.generation=1,.mounted=true};
    strcpy(catalog.items[0].path,"01-controlli/01-WAV-30s.wav");
    strcpy(catalog.items[1].path,"01-controlli/02-MP3-CBR-30s.mp3");
    strcpy(catalog.items[2].path,"99-fine/zz-fine-elenco.wav");
    mock_audio_t mock; sd_audio_t sd; web_audio_t web; browser_audio_t browser; player_t player;
    web_station_t station={.url=argv[2],.codec="MP3",.id="fixture"};
    web_catalog_t web_catalog={.stations=&station,.count=1};
    audio_port_t web_port=web_audio_port(&web,mock_audio_port(&mock),&web_catalog,NULL);
    player_init(&player,browser_audio_port(&browser,sd_audio_port(&sd,web_port,&catalog,NULL)));
    resource_arbiter_t resources; resources_init(&resources);
    player_bind_resources(&player,&resources);
    assert(player_request(&player,RADIO_SD,sd_item_request(catalog.snapshot.generation,0),tick())); wait_status(&player,PLAYER_PLAYING,6000);
    assert(sd_audio_command(&sd,CD_CMD_PAUSE)); pump(&player,80); assert(sd_audio_snapshot(&sd).paused);
    unsigned before=atomic_load(&frames); pump(&player,80); assert(atomic_load(&frames)==before);
    assert(sd_audio_command(&sd,CD_CMD_RESUME));
    uint32_t resumed_at=tick();
    while((sd_audio_snapshot(&sd).paused || atomic_load(&frames)==before) && tick()-resumed_at<5000)
        pump(&player,5);
    assert(!sd_audio_snapshot(&sd).paused && atomic_load(&frames)>before);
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
        assert(player_request(&player,source,0,tick()));
        wait_status(&player,PLAYER_PLAYING,source==RADIO_WEB?8000:3000);
        assert(!atomic_load(&catalog.leases));
        if(source!=RADIO_WEB) assert(atomic_load(&opens)==atomic_load(&closes));
        else assert(atomic_load(&web.web.phase)==WEB_LISTENING &&
                    atomic_load(&opens)==atomic_load(&closes)+1);
        assert(player_request(&player,RADIO_SD,sd_item_request(catalog.snapshot.generation,0),tick())); wait_status(&player,PLAYER_PLAYING,6000);
        assert(atomic_load(&opens)==atomic_load(&closes)+1 && !web.web.running);
    }
    /* The microphone shares audio ownership with the same SD/Web player. */
    resource_grant_t mic_grant=resources_request(&resources,SERVICE_MICROPHONE,1,
                                                 RESOURCE_AUDIO|RESOURCE_MICROPHONE|RESOURCE_P4,true);
    assert(mic_grant.result==RESOURCE_PENDING);
    player_stop(&player,tick()); wait_status(&player,PLAYER_STOPPED,5000);
    mic_grant=resources_retry(&resources,SERVICE_MICROPHONE,1);
    assert(mic_grant.result==RESOURCE_GRANTED);
    char mic_root[]="/tmp/radio-r06-mic-XXXXXX";
    assert(mkdtemp(mic_root) && !setenv("RADIO_MIC_TEST_ROOT",mic_root,1));
    mic_service_t *mic=mic_start(false); assert(mic);
    uint32_t mic_at=tick();
    while(mic_snapshot(mic).busy && tick()-mic_at<5000) usleep(1000);
    bool mic_queued=false;
    for(unsigned i=0;i<1000 && !mic_queued;i++) {
        mic_queued=mic_command(mic,MIC_RECORD,0,0,0,0);
        if(!mic_queued) usleep(1000);
    }
    assert(mic_queued);
    mic_at=tick();
    mic_snapshot_t mic_result;
    do { mic_result=mic_snapshot(mic); usleep(1000); }
    while((mic_result.busy || !mic_result.count) && tick()-mic_at<8000);
    assert(!mic_result.busy && mic_result.safe && mic_result.count==1);
    assert(mic_close(mic));
    char mic_file[400];
    snprintf(mic_file,sizeof(mic_file),"%s/%s",mic_root,mic_result.records[0].name);
    assert(!unlink(mic_file));
    char mic_sidecar[420];
    snprintf(mic_sidecar,sizeof(mic_sidecar),"%s.txt",mic_file);
    assert(!unlink(mic_sidecar));
    snprintf(mic_sidecar,sizeof(mic_sidecar),"%s.sha256",mic_file);
    assert(!unlink(mic_sidecar) && !rmdir(mic_root));
    assert(resources_release_request(&resources,SERVICE_MICROPHONE,mic_grant.token));
    assert(resources_release_confirm(&resources,SERVICE_MICROPHONE,mic_grant.token));
    assert(player_request(&player,RADIO_SD,sd_item_request(catalog.snapshot.generation,0),tick()));
    wait_status(&player,PLAYER_PLAYING,6000);
    if(getenv("RADIO_BROWSER_EXECUTABLE")) {
        assert(access(BROWSER_PCM_DIRECTORY,F_OK)!=0);
        browser_client_t client; browser_client_init(&client);
        assert(player_request(&player,RADIO_BROWSER,0,tick()));
        wait_status(&player,PLAYER_PLAYING,6000);
        assert(browser_client_start(&client)); wait_browser(&client,true);
        assert(!client.failed && client.frame_size>0);
        browser_client_stop(&client,tick()); wait_browser(&client,false);
        assert(browser_client_destroy(&client));
        assert(player_request(&player,RADIO_WEB,0,tick()));
        wait_status(&player,PLAYER_PLAYING,8000);
        assert(access(BROWSER_PCM_DIRECTORY,F_OK)!=0 && web.web.running);
        assert(player_request(&player,RADIO_BROWSER,0,tick()));
        wait_status(&player,PLAYER_PLAYING,6000);
        assert(!web.web.running && web.web.safe);
        assert(browser_client_start(&client)); wait_browser(&client,true);
        assert(!client.failed && client.frame_size>0);
        assert(kill(client.pid,SIGKILL)==0);
        wait_browser(&client,false);
        assert(client.failed && browser_client_destroy(&client));
        player_stop(&player,tick()); wait_status(&player,PLAYER_STOPPED,5000);
        assert(access(BROWSER_PCM_DIRECTORY,F_OK)!=0 && !browser.pcm.running);
        assert(player_request(&player,RADIO_SD,sd_item_request(catalog.snapshot.generation,0),tick()));
        wait_status(&player,PLAYER_PLAYING,6000);
    }
    resource_grant_t camera_grant=resources_request(&resources,SERVICE_CAMERA,1,
                                                    RESOURCE_CAMERA|RESOURCE_P4,true);
    assert(camera_grant.result==RESOURCE_PENDING);
    player_stop(&player,tick()); wait_status(&player,PLAYER_STOPPED,5000);
    camera_grant=resources_retry(&resources,SERVICE_CAMERA,1);
    assert(camera_grant.result==RESOURCE_GRANTED);
    camera_client_t *camera=camera_client_start(); assert(camera);
    uint32_t camera_at=tick();
    while(tick()-camera_at<5000 && camera->status.protocol!=CAM_PROTOCOL) {
        (void)camera_client_poll(camera); usleep(10000);
    }
    assert(camera->status.protocol==CAM_PROTOCOL);
    assert(camera_client_command(camera,CAM_PATTERN,0));
    camera_at=tick();
    while(tick()-camera_at<15000 &&
          (camera->status.count!=1 || camera->status.state!=CAM_READY)) {
        (void)camera_client_poll(camera); usleep(10000);
    }
    assert(camera->status.count==1 && camera->status.safe && !camera->status.error);
    assert(camera_client_quiesce(camera,true));
    assert(camera->status.safe && camera->status.state==CAM_FINISHED);
    assert(camera_client_close(camera));
    assert(resources_release_request(&resources,SERVICE_CAMERA,camera_grant.token));
    assert(resources_release_confirm(&resources,SERVICE_CAMERA,camera_grant.token));
    assert(player_request(&player,RADIO_SD,sd_item_request(catalog.snapshot.generation,0),tick()));
    wait_status(&player,PLAYER_PLAYING,6000);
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
    catalog.items[0].kind=SD_VIDEO_FILE;
    char exit_status[8];
    snprintf(exit_status,sizeof(exit_status),"%d",LOCAL_VIDEO_RUNTIME_MISSING);
    assert(!setenv("RADIO_TEST_VIDEO_EXIT",exit_status,1));
    assert(player_request(&player,RADIO_SD,sd_item_request(catalog.snapshot.generation,0),tick()));
    wait_status(&player,PLAYER_ERROR,3000);
    assert(sd_audio_snapshot(&sd).video_error==SD_VIDEO_ERROR_RUNTIME && !atomic_load(&catalog.leases));
    assert(!setenv("RADIO_TEST_VIDEO_EXIT","2",1));
    assert(player_request(&player,RADIO_SD,sd_item_request(catalog.snapshot.generation,0),tick()));
    wait_status(&player,PLAYER_ERROR,3000);
    assert(sd_audio_snapshot(&sd).video_error==SD_VIDEO_ERROR_PLAYBACK && !atomic_load(&catalog.leases));
    assert(!unsetenv("RADIO_TEST_VIDEO_EXIT"));
    assert(!setenv("RADIO_TEST_VIDEO_LOADED_ONLY","1",1));
    assert(player_request(&player,RADIO_SD,sd_item_request(catalog.snapshot.generation,0),tick()));
    uint32_t loaded_at=tick();
    while(player.status==PLAYER_STARTING && tick()-loaded_at<3000) pump(&player,5);
    assert(player.status==PLAYER_ERROR && !player.owned && !atomic_load(&catalog.leases));
    assert(!unsetenv("RADIO_TEST_VIDEO_LOADED_ONLY"));
    assert(player_request(&player,RADIO_SD,sd_item_request(catalog.snapshot.generation,0),tick()));
    wait_status(&player,PLAYER_PLAYING,3000);
    assert(sd_audio_snapshot(&sd).video && sd_audio_snapshot(&sd).video_error==SD_VIDEO_ERROR_NONE &&
           atomic_load(&catalog.leases)==1);
    assert(sd_video_command(&sd,(video_command_t){VIDEO_PAUSE,0,sd_audio_snapshot(&sd).session.id})); pump(&player,40); assert(sd_audio_snapshot(&sd).paused);
    player_stop(&player,tick()); wait_status(&player,PLAYER_STOPPED,3000);
    assert(!sd_audio_snapshot(&sd).video && !atomic_load(&catalog.leases));
    assert(player_request(&player,RADIO_SD,sd_item_request(catalog.snapshot.generation,0),tick()));
    wait_status(&player,PLAYER_PLAYING,3000);
    assert(sd_video_command(&sd,(video_command_t){VIDEO_PAUSE,0,sd_audio_snapshot(&sd).session.id})); pump(&player,40);
    assert(sd_video_command(&sd,(video_command_t){VIDEO_SEEK_PERCENT,50,sd_audio_snapshot(&sd).session.id}));
    wait_status(&player,PLAYER_ERROR,3000);
    assert(!player.owned && !atomic_load(&catalog.leases));
    assert(player_request(&player,RADIO_SD,sd_item_request(catalog.snapshot.generation,0),tick()));
    wait_status(&player,PLAYER_PLAYING,3000);
    pthread_mutex_lock(&catalog.lock); ++catalog.snapshot.generation; pthread_mutex_unlock(&catalog.lock);
    wait_status(&player,PLAYER_ERROR,3000);
    assert(!player.owned && !atomic_load(&catalog.leases));
    /* A selection queued before removal cannot play the replacement card. */
    unsigned stale=sd_item_request(catalog.snapshot.generation-1,1);
    assert(!player_request(&player,RADIO_SD,stale,tick()));
    assert(!player.owned && player.status==PLAYER_ERROR);
    assert(pins[BOARD_AMP_UNMUTE]==0 && pins[BOARD_AMP_POWER]==0 && pins[BOARD_AMP_FAULT]==1);
    assert(!web.web.running && web.web.safe && !web.selected);
    assert(atomic_load(&opens)==atomic_load(&closes) && !atomic_load(&catalog.leases)); close(catalog.root_fd);
    for(resource_service_t service=SERVICE_SCAN;service<SERVICE_COUNT;service++)
        assert(!resources_active(&resources,service));
    assert(entries("/proc/self/fd")==fd_baseline &&
           entries("/proc/self/task")==thread_baseline);
    assert(waitpid(-1,NULL,WNOHANG)==-1 && errno==ECHILD);
    puts("SD_AUDIO_PASS controls, PCM, real SD/Web adapters and loopback HTTP decoder, transitions FM/CD, removal, reinsertion, EOF, corrupt file, safe release");
}
