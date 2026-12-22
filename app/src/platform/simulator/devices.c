#include "src/platform/simulator/internal.h"

int simulator_bluetooth_test(simulator_t *s,const char *directory)
{
#define BT_CHECK(condition) do { if(!(condition)) { fprintf(stderr,"BT_UI_CHECK line=%d phase=%u busy=%u count=%u page=%u detail=%u\n",__LINE__,s->bluetooth.state.phase,s->bluetooth.state.busy,s->bluetooth.state.count,s->view.page,s->view.detail); return 2; } } while(0)
    simulator_pump(s,200); simulator_click(s,885,566); simulator_click(s,300,348);
    BT_CHECK(s->view.bluetooth_list);
    simulator_click(s,840,102); simulator_pump(s,800);
    BT_CHECK(s->bluetooth.state.busy && s->bluetooth.state.count==1);
    simulator_click(s,100,566); BT_CHECK(s->view.page==PAGE_HOME);
    simulator_click(s,885,566); simulator_click(s,300,348); simulator_click(s,840,102); simulator_pump(s,900);
    BT_CHECK(!s->bluetooth.state.busy && s->bluetooth.state.phase==BT_CANCELLED);
    simulator_click(s,240,198); simulator_click(s,120,365); simulator_pump(s,1000);
    BT_CHECK(s->bluetooth.state.devices[0].paired);
    simulator_click(s,375,365); simulator_pump(s,1000); BT_CHECK(s->bluetooth.state.devices[0].pcm);
    BT_CHECK(simulator_capture(s,directory,"u21-worker-connected"));
    simulator_click(s,620,365); simulator_pump(s,1000); BT_CHECK(!s->bluetooth.state.devices[0].connected);
    simulator_click(s,870,365); simulator_click(s,130,307); simulator_pump(s,1000);
    BT_CHECK(!s->bluetooth.state.count && !s->mock.starts);
    puts("BT_UI_WORKER_PASS: discovery/cancel, navigation, pairing, connection, disconnect, forget, no audio");
    return 0;
#undef BT_CHECK
}
typedef struct { unsigned operation,id; } camera_ui_fixture_t;

static bool camera_fixture_command(void *context,unsigned operation,unsigned id)
{
    camera_ui_fixture_t *fixture=context;
    *fixture=(camera_ui_fixture_t){operation,id};
    return true;
}

static void camera_swipe(simulator_t *s,int from,int to)
{
    int y=265,simulator_step=from<to?22:-22;
    simulator_pointer_event(s,SDL_MOUSEBUTTONDOWN,from,y);
    simulator_pump(s,35);
    for(int x=from;simulator_step>0?x<to:x>to;x+=simulator_step) {
        SDL_Event motion={0};
        motion.type=SDL_MOUSEMOTION;
        motion.motion.windowID=s->window_id;
        motion.motion.state=SDL_BUTTON_LMASK;
        motion.motion.x=x; motion.motion.y=y;
        SDL_PushEvent(&motion);
        simulator_pump(s,12);
    }
    simulator_pointer_event(s,SDL_MOUSEBUTTONUP,to,y);
    simulator_pump(s,65);
}

int simulator_camera_test(simulator_t *s,const char *directory)
{
    camera_client_t *camera=calloc(1,sizeof(*camera));
    if(!camera) return 2;
    pthread_mutex_init(&camera->mutex,NULL);
    camera->status=(cam_snapshot_t){.state=CAM_READY,.safe=1,.count=6,.selected=1};
    snprintf(camera->status.message,sizeof(camera->status.message),"Foto salvata e verificata");
    for(unsigned i=0;i<6;i++) {
        camera->status.records[i].id=i+1;
        camera->status.records[i].pattern=i%2;
        for(unsigned y=0;y<CAM_THUMB_H;y++) for(unsigned x=0;x<CAM_THUMB_W;x++)
            camera->pixels.thumbs[i][y*CAM_THUMB_W+x]=(uint16_t)(((x/23+i)%7)*0x2492);
    }
    const char *raw=getenv("RADIO_CAMERA_FIXTURE");
    if(raw) {
        uint8_t *data=malloc(CAM_BYTES); FILE *f=fopen(raw,"rb");
        bool good=data && f && fread(data,1,CAM_BYTES,f)==CAM_BYTES && cam_convert(data,CAM_BYTES,camera->pixels.full,CAM_WIDTH,CAM_HEIGHT);
        if(f) fclose(f);
        free(data);
        if(!good) return 2;
        cam_thumbnail(camera->pixels.full,camera->pixels.thumbs[0]);
    }
    if(!radio_view_camera_state(&s->view,&camera->status,&camera->pixels,0)) return 2;
    const ui_page_t pages[]={PAGE_CAMERA,PAGE_GALLERY,PAGE_PHOTO,PAGE_CAMERA_DETAILS};
    const char *names[]={"camera","gallery","photo-1to1","details"};
    for(unsigned i=0;i<4;i++) {
        s->view.page=pages[i]; s->view.camera_zoom=true; s->view.dirty=true;
        simulator_pump(s,80); if(!simulator_capture(s,directory,names[i])) return 2;
    }
    camera_ui_fixture_t fixture={0};
    app_runtime_bind_camera(s->view.application,&fixture,camera_fixture_command);
    camera->pixels.advanced_gallery=true;
    camera->pixels.orientation[0]=1;
    s->view.page=PAGE_PHOTO;
    if(!radio_view_camera_state(&s->view,&camera->status,&camera->pixels,0)) return 2;
    simulator_pump(s,80);
    camera_swipe(s,180,520);
    if(fixture.operation) { fprintf(stderr,"Unexpected camera edge action %u/%u\n",fixture.operation,fixture.id); return 2; }
    camera_swipe(s,520,180);
    if(fixture.operation!=CAM_LOAD || fixture.id!=2 || s->view.camera_zoom) {
        fprintf(stderr,"Camera next action %u/%u zoom=%u\n",fixture.operation,fixture.id,s->view.camera_zoom);
        return 2;
    }
    camera->status.selected=2;
    if(!radio_view_camera_state(&s->view,&camera->status,&camera->pixels,0)) return 2;
    simulator_pump(s,80);
    camera_swipe(s,180,520);
    if(fixture.operation!=CAM_LOAD || fixture.id!=1) {
        fprintf(stderr,"Camera previous action %u/%u\n",fixture.operation,fixture.id);
        return 2;
    }
    simulator_click(s,900,291);
    if(fixture.operation!=CAM_ROTATE || fixture.id!=2) {
        fprintf(stderr,"Camera rotate action %u/%u\n",fixture.operation,fixture.id);
        return 2;
    }
    camera->pixels.orientation[1]=1;
    if(!radio_view_camera_state(&s->view,&camera->status,&camera->pixels,0)) return 2;
    simulator_pump(s,80);
    if(!simulator_capture(s,directory,"photo-rotated")) return 2;
    app_runtime_bind_camera(s->view.application,NULL,NULL);
    (void)radio_view_camera_state(&s->view,NULL,NULL,0);
    pthread_mutex_destroy(&camera->mutex); free(camera);
    puts("CAMERA_UI_PASS: swipe, boundary, rotate intent, zoom reset");
    return 0;
}
int simulator_microphone_test(simulator_t *s,const char *directory)
{
    s->view.page=PAGE_SETTINGS; s->view.settings_focus=8; s->view.dirty=true; simulator_pump(s,80);
    if(!simulator_capture(s,directory,"microphone-settings")) return 2;
    simulator_click(s,350,400);
    if(s->view.page!=PAGE_MICROPHONE) return 2;
    if(!simulator_capture(s,directory,"microphone-empty")) return 2;
    simulator_click(s,200,144); if(s->view.microphone_source!=1) return 2;
    simulator_click(s,200,144); if(s->view.microphone_source!=2) return 2;
    s->view.microphone_status=(mic_snapshot_t){.safe=true,.count=2,.state=MIC_IDLE};
    for(unsigned i=0;i<2;i++) {
        s->view.microphone_status.records[i]=(mic_record_t){.id=i+1,.source=i,.frames=480000};
        snprintf(s->view.microphone_status.records[i].hash,65,"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef");
    }
    snprintf(s->view.microphone_status.message,192,"SIMULAZIONE UI - nessun audio acquisito");
    s->view.dirty=true; simulator_pump(s,80); if(!simulator_capture(s,directory,"microphone-archive")) return 2;
    simulator_click(s,300,350); if(s->view.microphone_selected!=1) return 2;
    s->view.microphone_status.busy=true; s->view.microphone_status.state=MIC_RECORDING;
    s->view.microphone_status.elapsed=4; s->view.microphone_status.levels[0].peak=12000;
    s->view.dirty=true; simulator_pump(s,80); if(!simulator_capture(s,directory,"microphone-recording")) return 2;
    simulator_click(s,200,144); if(s->view.microphone_source!=2) return 2; /* Busy source locked. */
    s->view.microphone_status.busy=false; s->view.microphone_status.safe=false;
    snprintf(s->view.microphone_status.message,192,"Cleanup non confermato: audio bloccato");
    s->view.dirty=true; simulator_pump(s,80); if(!simulator_capture(s,directory,"microphone-blocked")) return 2;
    s->view.microphone_status.safe=true;
    printf("MIC_UI_PASS simulated_states_only=1 navigation=1 source_lock=1 archive_selection=1\n");
    return 0;
}
