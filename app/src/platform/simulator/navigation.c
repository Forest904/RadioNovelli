#include "src/core/audio/presets.h"
#include "src/platform/simulator/internal.h"

typedef struct { unsigned calls; wifi_action_t action; char password[WIFI_SECRET_SIZE]; wifi_network_t network; } wifi_fixture_t;
typedef struct { unsigned calls; bt_action_t action; char path[128]; } bt_fixture_t;
static bool bt_request_fixture(void *context,bt_action_t action,const char *path)
{ bt_fixture_t *f=context; f->calls++; f->action=action; snprintf(f->path,sizeof(f->path),"%s",path?path:""); return true; }
static bool wifi_request_fixture(void *context,wifi_action_t action,const wifi_network_t *network,const char *password)
{
    if(action==WIFI_CONNECT && !password && network &&
       network->security!=WIFI_OPEN && network->security!=WIFI_OWE) return false;
    wifi_fixture_t *f=context; ++f->calls; f->action=action;
    if(network) f->network=*network;
    if(password) snprintf(f->password,sizeof(f->password),"%s",password);
    return true;
}

int simulator_self_test(simulator_t *s, const char *directory)
{
    unsigned checks=0;
#define CHECK(condition) do { ++checks; if(!(condition)) { fprintf(stderr,"FAIL check %u line %d: %s\n",checks,__LINE__,#condition); return 1; } } while(0)
    simulator_pump(s,60);
    CHECK(s->view.page==PAGE_HOME && s->player.status==PLAYER_STOPPED && s->mock.starts==0);
    CHECK(simulator_labels_fit(s->view.screen));
    CHECK(simulator_capture(s,directory,"u04-home"));
    s->view.page=PAGE_DETAIL; s->view.detail=0;
    for(unsigned state=UI_SAVE_UNCHANGED;state<=UI_SAVE_UNCONFIRMED;++state) {
        s->view.save_state=(ui_save_state_t)state;
        s->view.dirty=true; simulator_pump(s,30);
        CHECK(simulator_labels_fit(s->view.screen));
    }
    s->view.save_state=UI_SAVE_UNCHANGED;
    s->view.page=PAGE_HOME; s->view.dirty=true; simulator_pump(s,30);
    cellular_state_t cellular={.phase=CELL_PIN,.message="SIM: inserire il PIN (un solo tentativo)"};
    radio_view_network_state(&s->view,&cellular,NULL,NULL); s->view.page=PAGE_DETAIL; s->view.detail=8; s->view.dirty=true;
    simulator_pump(s,30); CHECK(simulator_labels_fit(s->view.screen));
    CHECK(simulator_capture(s,directory,"v1-cellular-pin"));
    simulator_click(s,800,290); /* PIN form must be masked, never a Wi-Fi password form. */
    CHECK(s->view.form.root && s->view.form.model.kind==FORM_PIN);
    CHECK(lv_textarea_get_password_mode(s->view.form.field)); ui_form_close(&s->view.form);
    cellular.phase=CELL_ONLINE;
    radio_view_network_state(&s->view,&cellular,NULL,NULL); simulator_pump(s,30);
    radio_view_network_state(&s->view,&cellular,NULL,NULL);
    CHECK(!s->view.dirty);
    s->view.page=PAGE_SETTINGS; s->view.dirty=true; simulator_pump(s,30);
    lv_obj_t *lte_button=lv_obj_get_child(s->view.settings_list,9);
    CHECK(lte_button && strstr(lv_label_get_text(lv_obj_get_child(lte_button,0)),"Connesso"));
    cellular.phase=CELL_WIFI; cellular.wifi_selected=true;
    radio_view_network_state(&s->view,&cellular,NULL,NULL); simulator_pump(s,30);
    lte_button=lv_obj_get_child(s->view.settings_list,9);
    CHECK(lte_button && strstr(lv_label_get_text(lv_obj_get_child(lte_button,0)),"Non connesso"));
    radio_view_network_state(&s->view,NULL,NULL,NULL); s->view.page=PAGE_HOME; s->view.dirty=true; simulator_pump(s,30);
    /* Exercise the reusable component independently of mock audio fixtures. */
    lv_obj_t *catalog_host=lv_obj_create(lv_layer_top());
    lv_obj_set_size(catalog_host,1024,600);
    lv_obj_set_style_pad_all(catalog_host,0,0);
    carousel_t catalog_probe;
    const radio_collection_t empty={NULL,0};
    carousel_create(&catalog_probe,catalog_host,&empty,0,-1,NULL,NULL,NULL,NULL,NULL);
    carousel_focus(&catalog_probe,99);
    CHECK(catalog_probe.focus==0);
    lv_obj_clean(catalog_host);
    radio_item_t many[80];
    for(unsigned i=0;i<80;++i) many[i]=(radio_item_t){.title="Una stazione con un nome particolarmente lungo da leggere per intero"};
    radio_collection_t long_catalog={many,80};
    carousel_create(&catalog_probe,catalog_host,&long_catalog,79,-1,NULL,NULL,NULL,NULL,NULL);
    lv_obj_update_layout(catalog_host);
    CHECK(catalog_probe.focus==79);
    CHECK(simulator_labels_fit(catalog_probe.track));
    CHECK(abs(lv_obj_get_scroll_x(catalog_probe.track)-79*332)<=1);
    carousel_focus(&catalog_probe,999);
    CHECK(catalog_probe.focus==79);
    carousel_focus(&catalog_probe,0);
    CHECK(lv_obj_get_scroll_x(catalog_probe.track)==0);
    /* A background scan may publish another station before the UI rebuilds.
     * Scroll callbacks must use the number of cards actually rendered. */
    lv_obj_clean(catalog_host);
    long_catalog.count=30;
    carousel_create(&catalog_probe,catalog_host,&long_catalog,0,-1,NULL,NULL,NULL,NULL,NULL);
    long_catalog.count=31;
    lv_obj_scroll_to_x(catalog_probe.track,29*332,LV_ANIM_OFF);
    lv_obj_send_event(catalog_probe.track,LV_EVENT_SCROLL_END,NULL);
    CHECK(catalog_probe.rendered_count==30 && catalog_probe.focus==29);
    lv_obj_delete(catalog_host);

    simulator_click(s,890,564);
    simulator_click(s,300,286); /* Wi-Fi settings row. */
    CHECK(s->view.page==PAGE_DETAIL && s->view.detail==3);
    simulator_click(s,260,300);
    CHECK(s->view.form.root && s->view.form.model.active);
    CHECK(lv_textarea_get_password_mode(s->view.form.field));
    CHECK(strcmp(lv_textarea_get_text(s->view.form.field),"")==0);
    CHECK(simulator_capture(s,directory,"u08-keyboard"));
    /* Enter a character through the actual pointer/keyboard path. */
    simulator_click(s,140,250);
    CHECK(strlen(lv_textarea_get_text(s->view.form.field))>0);
    simulator_pointer_event(s,SDL_MOUSEBUTTONDOWN,900,106); simulator_pump(s,40);
    CHECK(!lv_textarea_get_password_mode(s->view.form.field));
    simulator_pointer_event(s,SDL_MOUSEBUTTONUP,900,106); simulator_pump(s,40);
    CHECK(lv_textarea_get_password_mode(s->view.form.field));
    simulator_click(s,900,34);
    CHECK(!s->view.form.root && !s->view.password_tested);
    for(size_t i=0;i<sizeof(s->view.form.model);++i)
        CHECK(((unsigned char *)&s->view.form.model)[i]==0);
    simulator_click(s,260,300);
    lv_obj_t *keyboard=lv_obj_get_child(s->view.form.root,-1);
    lv_obj_send_event(keyboard,LV_EVENT_READY,NULL);
    CHECK(s->view.form.root && !s->view.password_tested);
    CHECK(strlen(lv_label_get_text(s->view.form.error))>0);
    lv_textarea_set_text(s->view.form.field,"U08-test-only");
    lv_obj_send_event(keyboard,LV_EVENT_READY,NULL); simulator_pump(s,40);
    CHECK(!s->view.form.root && s->view.password_tested);
    simulator_click(s,260,300);
    simulator_key(s,SDLK_SPACE,true); simulator_key(s,SDLK_SPACE,false);
    CHECK(!s->view.form.root && s->controls.power==CONTROL_STANDBY);
    simulator_click(s,500,300);
    simulator_click(s,110,564);
    CHECK(s->view.page==PAGE_HOME && s->mock.starts==0);

    simulator_click(s,110,348); /* Home -> FM shortcut, through the SDL input driver. */
    CHECK(s->view.page==PAGE_RADIO && s->view.radio_tab==RADIO_FM && s->mock.starts==0);
    simulator_click(s,170,250);
    CHECK(s->player.status==PLAYER_STARTING);
    simulator_click(s,646,566); /* Browse Music while the FM request is pending. */
    CHECK(s->view.page==PAGE_MUSIC && s->player.source==RADIO_FM);
    simulator_pump(s,300);
    CHECK(s->player.status==PLAYER_PLAYING && s->player.source==RADIO_FM);
    CHECK(simulator_labels_fit(s->view.screen));
    CHECK(simulator_capture(s,directory,"u04-music-browsing"));
    simulator_click(s,400,498);
    CHECK(s->view.page==PAGE_RADIO && s->view.radio_tab==RADIO_FM);
    CHECK(simulator_capture(s,directory,"u04-fm"));
    unsigned drag_starts=s->mock.starts;
    station_carousel_t *fm_row=&s->view.station_carousel;
    CHECK(fm_row->track && s->view.carousel_source==RADIO_FM);
    CHECK(!simulator_find_label(s->view.screen,"Nessun servizio DAB rilevato"));
    CHECK(simulator_find_label(s->view.screen,"RadioNovelli"));
    strcpy(s->view.clock,"18:42"); simulator_pump(s,40);
    CHECK(simulator_find_label(s->view.screen,"18:42"));
    CHECK(!simulator_find_label(s->view.screen,"Salva selezione"));
    unsigned retained_focus=s->view.focus[RADIO_FM];
    radio_view_input(&s->view,INPUT_NAVIGATE,1,lv_tick_get()); simulator_pump(s,40);
    CHECK(s->view.focus[RADIO_FM]!=retained_focus && s->mock.starts==drag_starts);

    /* Manual tuning remains available without affecting the station rows. */
    unsigned fm_starts=s->mock.starts;
    s->view.fm_manual=true; s->view.dirty=true; simulator_pump(s,40);
    CHECK(s->view.fm_slider);
    lv_slider_set_value(s->view.fm_slider,(98600-FM_MIN_KHZ)/FM_STEP_KHZ,LV_ANIM_OFF);
    lv_obj_send_event(s->view.fm_slider,LV_EVENT_VALUE_CHANGED,NULL);
    CHECK(s->view.fm_draft==98600 && s->mock.starts==fm_starts);
    lv_obj_send_event(s->view.fm_slider,LV_EVENT_RELEASED,NULL);
    CHECK(s->player.status==PLAYER_STARTING && s->mock.starts==fm_starts+1);
    simulator_pump(s,300);
    CHECK(s->player.fm_frequency==98700);
    CHECK(simulator_capture(s,directory,"u11-fm-controls"));
    s->view.fm_manual=false;
    const radio_catalog_t *original_catalog=s->view.catalog;
    radio_catalog_t named_catalog=*original_catalog;
    const radio_item_t stations[]={{"FM 87,60","87,60 MHz",87600},
                                   {"Nome salvato","98,70 MHz",98700}};
    named_catalog.sources[RADIO_FM]=(radio_collection_t){stations,2};
    fm_rds_t live_ps={.valid=true,.frequency=98700,.name="PS LIVE"};
    s->view.catalog=&named_catalog;
    s->view.fm_real=true;
    s->view.fm_rds=&live_ps;
    s->view.station_scroll[RADIO_FM]=fm_row->scroll=0;
    s->view.dirty=true; simulator_pump(s,40);
    CHECK(!strcmp(lv_label_get_text(fm_row->cards[1].name),"PS LIVE"));
    live_ps.valid=false; s->view.dirty=true; simulator_pump(s,40);
    CHECK(!strncmp(lv_label_get_text(fm_row->cards[1].name),"Nome",4));
    CHECK(simulator_capture(s,directory,"fm-catalog-cached-name"));
    s->view.fm_rds=NULL;
    s->view.catalog=original_catalog;
    s->view.fm_real=false;
    s->view.dirty=true; simulator_pump(s,40);
    simulator_click(s,960,498); simulator_pump(s,300);
    CHECK(s->player.status==PLAYER_STOPPED);
    /* Restore the fixture expected by the existing navigation regression. */
    radio_view_input(&s->view,INPUT_NAVIGATE,-100,lv_tick_get()); simulator_pump(s,40);
    simulator_click(s,170,250); simulator_pump(s,300);
    drag_starts=s->mock.starts;

    radio_view_input(&s->view,INPUT_NAVIGATE,-100,lv_tick_get()); simulator_pump(s,40);
    CHECK(s->view.focus[RADIO_FM]==0 && s->mock.starts==drag_starts);

    unsigned starts=s->mock.starts;
    simulator_click(s,243,104);
    CHECK(s->view.radio_tab==RADIO_DAB && !fm_row->track && s->player.source==RADIO_FM);
    CHECK(simulator_capture(s,directory,"u04-dab"));
    s->view.dab_legacy_unverified=true; s->view.dirty=true; simulator_pump(s,40);
    simulator_click(s,170,250);
    CHECK(s->mock.starts==starts && s->player.source==RADIO_FM);
    CHECK(simulator_capture(s,directory,"consolidation9-dab-unverified"));
    s->view.fm_real=true; s->view.dirty=true; simulator_pump(s,40);
    CHECK(simulator_capture(s,directory,"dab-services-unverified"));
    simulator_click(s,80,152);
    CHECK(s->view.dab_scan_confirm && !app_runtime_scan_rescan_pending(&s->application));
    CHECK(simulator_capture(s,directory,"dab-scan-confirm"));
    simulator_click(s,740,290);
    CHECK(!s->view.dab_scan_confirm && !app_runtime_scan_rescan_pending(&s->application));
    simulator_click(s,240,152);
    CHECK(app_runtime_scan_rescan_pending(&s->application) && s->application.scan_mode==1);
    simulator_click(s,80,152);
    CHECK(!app_runtime_scan_rescan_pending(&s->application));
    simulator_click(s,80,152); simulator_click(s,230,290);
    CHECK(app_runtime_scan_rescan_pending(&s->application) && s->application.scan_mode==2);
    simulator_click(s,80,152);
    CHECK(!app_runtime_scan_rescan_pending(&s->application));
    const radio_catalog_t *saved_catalog=s->view.catalog;
    radio_catalog_t dab_fixture=*saved_catalog;
    const radio_item_t dab_service={"Radio servizio verificato","Multiplex di prova",0};
    dab_fixture.sources[RADIO_DAB]=(radio_collection_t){&dab_service,1};
    s->view.catalog=&dab_fixture;
    s->application.dab_verified=true;
    s->view.dab_legacy_unverified=false;
    s->view.dirty=true; simulator_pump(s,40);
    CHECK(simulator_labels_fit(s->view.screen));
    CHECK(simulator_capture(s,directory,"dab-services-verified"));
    static const uint8_t dab_keys[][DAB_FINGERPRINT_SIZE]={{42}};
    s->view.dab_favorite_keys=dab_keys; s->view.dab_favorite_count=1;
    s->view.dab_legacy_unverified=true; s->view.dirty=true; simulator_pump(s,40);
    simulator_click(s,282,212);
    CHECK(s->view.personal.favorites[RADIO_DAB].count==1 && s->mock.starts==starts);
    CHECK(s->view.station_carousel.cards[0].favorite);
    simulator_click(s,170,250);
    CHECK(s->mock.starts==starts);
    s->view.dab_favorite_count=0;
    s->view.catalog=saved_catalog;
    s->application.dab_verified=false;
    s->view.fm_real=false;

    s->view.dab_legacy_unverified=false; s->view.dirty=true; simulator_pump(s,40);
    simulator_click(s,960,498);
    CHECK(s->player.status==PLAYER_STOPPED);
    simulator_click(s,95,104);
    simulator_click(s,170,250);
    simulator_click(s,960,498);
    simulator_pump(s,300);
    CHECK(s->player.status==PLAYER_STOPPED);
    simulator_click(s,900,566);
    CHECK(s->view.page==PAGE_SETTINGS && s->mock.starts==starts+1);
    CHECK(simulator_labels_fit(s->view.screen));
    CHECK(simulator_capture(s,directory,"u04-settings"));
    for(unsigned i=0;i<6;++i) {
        simulator_click(s,440,106+(int)i*60);
        CHECK(s->view.page==PAGE_DETAIL && s->view.detail==i);
        CHECK(simulator_labels_fit(s->view.screen));
        if(i==2) {
            CHECK(simulator_capture(s,directory,"uscite-audio"));
            CHECK(simulator_find_label(s->view.screen,"Uscite audio"));
        }
        if(i==5) {
            s->view.fm_real=true;
            for(unsigned time_available=0;time_available<2;++time_available) {
                if(time_available) app_runtime_bind_time(&s->application,NULL,
                    simulator_diagnostic_time_submit,simulator_diagnostic_time_snapshot);
                (void)app_runtime_scan_observe(&s->application,false,false,false,true,false);
                s->view.dirty=true; simulator_pump(s,40);
                simulator_click(s,time_available?550:250,time_available?326:300);
                CHECK(app_runtime_scan_rescan_pending(&s->application));
                app_runtime_scan_rescan_ack(&s->application);
                (void)app_runtime_scan_observe(&s->application,true,false,false,true,false);
                s->view.dirty=true; simulator_pump(s,40);
                CHECK(simulator_labels_fit(s->view.screen));
                CHECK(simulator_capture(s,directory,time_available?"fm-scan-stop-time":"fm-scan-stop"));
                simulator_click(s,time_available?550:250,time_available?326:300);
                CHECK(!app_runtime_scan_rescan_pending(&s->application));
                CHECK(app_runtime_scan_plan(&s->application,
                    (app_scan_inputs_t){.scan_running=true}).cancel);
            }
            app_runtime_bind_time(&s->application,NULL,NULL,NULL);
            (void)app_runtime_scan_observe(&s->application,false,false,false,true,false);
            s->view.fm_real=false;
            s->view.dirty=true; simulator_pump(s,40);
        }
        simulator_click(s,46,30);
        CHECK(s->view.page==PAGE_SETTINGS);
    }
    s->view.page=PAGE_RADIO; s->view.radio_tab=RADIO_FM;
    s->view.dirty=true; simulator_pump(s,40);
    unsigned starts_before=s->mock.starts;
    s->view.station_scroll[RADIO_FM]=fm_row->scroll=0; s->view.dirty=true; simulator_pump(s,40);
    simulator_click(s,580,212);
    CHECK(s->view.personal.favorites[RADIO_FM].count==1 && s->mock.starts==starts_before);
    CHECK(s->view.station_order[0]==1 && fm_row->cards[0].favorite);
    CHECK(simulator_capture(s,directory,"preferiti-fm"));
    simulator_click(s,282,212);
    CHECK(s->view.personal.favorites[RADIO_FM].count==0 && s->view.station_order[0]==0);
    simulator_click(s,170,250); simulator_pump(s,290);
    CHECK(s->player.status==PLAYER_PLAYING && s->player.source==RADIO_FM);
    simulator_click(s,960,498);
    CHECK(s->player.status==PLAYER_STOPPED);
    simulator_click(s,900,566);
    radio_view_input(&s->view,INPUT_NAVIGATE,11,SDL_GetTicks());
    simulator_pump(s,40);
    lv_obj_t *eq_link=simulator_find_label(s->view.screen,"Equalizzatore");
    CHECK(eq_link);
    lv_obj_send_event(lv_obj_get_parent(eq_link),LV_EVENT_CLICKED,NULL); simulator_pump(s,40);
    CHECK(s->view.page==PAGE_DETAIL && s->view.eq_sliders[2]);
    CHECK(simulator_labels_fit(s->view.screen));
    CHECK(simulator_capture(s,directory,"equalizzatore"));
    lv_obj_t *slider=s->view.eq_sliders[2];
    lv_slider_set_value(slider,eq_slider_position(3),LV_ANIM_OFF);
    lv_obj_send_event(slider,LV_EVENT_VALUE_CHANGED,NULL);
    CHECK(s->view.eq.curve[EQ_INTERNAL].db[2]==3);
    lv_area_t area;
    lv_obj_get_coords(slider,&area);
    CHECK(area.y2-area.y1>area.x2-area.x1);
    eq_preset_t legacy={.name="Ascolto"};
    memcpy(legacy.curve,s->view.eq.curve,sizeof(legacy.curve));
    CHECK(app_runtime_preset_add(&s->application,&legacy)==PERSONAL_ADDED);
    simulator_pump(s,40);
    for(unsigned id=0;id<EQ_CUSTOM;++id) {
        lv_obj_t *name=simulator_find_label(s->view.screen,eq_factory(id)->name);
        CHECK(name);
        lv_obj_send_event(lv_obj_get_parent(name),LV_EVENT_CLICKED,NULL);
        simulator_pump(s,40);
        CHECK(eq_identify(&s->view.eq)==id && !s->view.form.root);
    }
    radio_view_input(&s->view,INPUT_NAVIGATE,-1,SDL_GetTicks());
    simulator_pump(s,40);
    CHECK(eq_identify(&s->view.eq)==EQ_BRIGHT);
    const char *choices[]={"Ripristina","I miei preset","Ascolto"};
    for(unsigned i=0;i<3;i++) {
        lv_obj_t *button=simulator_find_label(s->view.screen,choices[i]);
        CHECK(button);
        lv_obj_send_event(lv_obj_get_parent(button),LV_EVENT_CLICKED,NULL);
        simulator_pump(s,40);
        if(!i) CHECK(eq_identify(&s->view.eq)==EQ_NATURAL);
    }
    CHECK(s->view.eq.curve[EQ_INTERNAL].db[2]==3 && s->mock.starts==starts_before+1);
    CHECK(eq_identify(&s->view.eq)==EQ_CUSTOM);
    const char *remove[]={"Elimina…","Ascolto","Annulla","Elimina…","Ascolto","Conferma"};
    for(unsigned i=0;i<6;i++) {
        CHECK(s->view.personal.presets.count==1);
        lv_obj_t *button=simulator_find_label(s->view.screen,remove[i]);
        CHECK(button);
        lv_obj_send_event(lv_obj_get_parent(button),LV_EVENT_CLICKED,NULL);
        simulator_pump(s,40);
    }
    CHECK(!s->view.personal.presets.count && s->view.eq.curve[EQ_INTERNAL].db[2]==3);
    simulator_click(s,46,30);
    s->view.settings_focus=0; s->view.dirty=true; simulator_pump(s,40);
    if(s->view.settings_list) lv_obj_scroll_to_y(s->view.settings_list,0,LV_ANIM_OFF);
    radio_view_input(&s->view,INPUT_NAVIGATE,6,SDL_GetTicks());
    simulator_pump(s,40);
    CHECK(s->view.settings_focus==6);
    simulator_click(s,350,400);
    CHECK(s->view.page==PAGE_DETAIL && simulator_find_label(s->view.screen,"Aggiornamenti"));
    s->view.app_version="connected-11";
    s->view.update=(update_status_t){.configured=true};
    s->view.dirty=true; simulator_pump(s,40);
    CHECK(simulator_find_label(s->view.screen,"connected-11") && simulator_find_label(s->view.screen,"Non disponibile"));
    CHECK(simulator_find_label(s->view.screen,"Offline"));
    update_action_t requested=UPDATE_INSTALL;
    s->application.ports.connected_context=&requested; s->application.ports.update_request=simulator_record_update;
    s->view.update.online=true; s->view.update.checked=true;
    strcpy(s->view.update.previous,"connected-10");
    s->view.dirty=true; simulator_pump(s,40);
    CHECK(simulator_find_label(s->view.screen,"connected-10"));
    CHECK(simulator_find_label(s->view.screen,"Nessun aggiornamento disponibile"));
    simulator_click(s,180,368); CHECK(requested==UPDATE_CHECK);
    s->view.update.checking=true; s->view.dirty=true; simulator_pump(s,40);
    CHECK(simulator_find_label(s->view.screen,"Verifica in corso"));
    s->view.update.checking=false;
    strcpy(s->view.update.available,"connected-12");
    s->view.dirty=true; simulator_pump(s,40);
    CHECK(simulator_find_label(s->view.screen,"connected-12") && !simulator_find_label(s->view.screen,"Installa"));
    simulator_click(s,495,368); CHECK(requested==UPDATE_DOWNLOAD);
    s->view.update.busy=true;
    strcpy(s->view.update.notice,"Download in corso");
    s->view.dirty=true; simulator_pump(s,40);
    CHECK(simulator_find_label(s->view.screen,"Download in corso · 0%"));
    requested=UPDATE_CHECK; simulator_click(s,495,368); CHECK(requested==UPDATE_CHECK);
    s->view.update.busy=false;
    strcpy(s->view.update.notice,"Download non riuscito");
    s->view.dirty=true; simulator_pump(s,40);
    CHECK(simulator_find_label(s->view.screen,"Download non riuscito"));
    s->view.update.staged=true; s->view.update.notice[0]=0;
    s->view.dirty=true; simulator_pump(s,40);
    CHECK(simulator_labels_fit(s->view.screen) && simulator_find_label(s->view.screen,"Installa"));
    simulator_click(s,495,368); CHECK(requested==UPDATE_INSTALL);
    s->application.ports.update_request=NULL; s->application.ports.connected_context=NULL;
    s->view.app_version=NULL; s->view.update=(update_status_t){0};
    s->view.settings_focus=0;
    simulator_click(s,46,30); CHECK(s->view.page==PAGE_SETTINGS);
    simulator_click(s,646,566);
    simulator_click(s,246,104); /* microSD */
    simulator_click(s,300,190);
    simulator_pump(s,300);
    CHECK(s->player.source==RADIO_SD && s->player.status==PLAYER_PLAYING);
    CHECK(simulator_labels_fit(s->view.screen));
    CHECK(simulator_capture(s,directory,"u04-sd"));
    simulator_click(s,960,498);
    s->mock.fail_next=true;
    simulator_click(s,300,190);
    simulator_pump(s,300);
    CHECK(s->player.status==PLAYER_ERROR);
    CHECK(simulator_capture(s,directory,"u04-error"));
    simulator_click(s,960,498);
    for(unsigned i=0;i<30;++i) {
        simulator_click(s,(i%4)*252+130,566);
        CHECK(s->player.status==PLAYER_STOPPED);
    }
    simulator_click(s,394,566);
    s->view.radio_tab=RADIO_FM;
    unsigned initial_focus=s->view.focus[RADIO_FM];
    unsigned initial_starts=s->mock.starts;
    simulator_key(s,SDLK_RIGHT,true); simulator_key(s,SDLK_RIGHT,false);
    CHECK(s->view.focus[RADIO_FM]==initial_focus+1 && s->mock.starts==initial_starts);
    simulator_key(s,SDLK_LEFT,true); simulator_key(s,SDLK_LEFT,false);
    CHECK(s->view.focus[RADIO_FM]==initial_focus);
    simulator_key(s,SDLK_UP,true); simulator_key(s,SDLK_UP,false);
    CHECK(s->controls.volume==26 && s->controls.volume_visible);
    simulator_key(s,SDLK_DOWN,true); simulator_key(s,SDLK_DOWN,false);
    CHECK(s->controls.volume==25);
    simulator_key(s,SDLK_m,true); simulator_key(s,SDLK_m,false);
    CHECK(s->controls.muted && simulator_labels_fit(s->view.screen));
    CHECK(simulator_capture(s,directory,"u06-volume"));
    simulator_key(s,SDLK_m,true); simulator_key(s,SDLK_m,false);
    CHECK(!s->controls.muted);
    simulator_click(s,170,250); simulator_pump(s,300);
    CHECK(s->player.status==PLAYER_PLAYING);
    simulator_key(s,SDLK_SPACE,true); simulator_key(s,SDLK_SPACE,false);
    CHECK(s->controls.power==CONTROL_STANDBY && s->player.status==PLAYER_STOPPED);
    CHECK(simulator_labels_fit(s->view.screen) && simulator_capture(s,directory,"u06-standby"));
    initial_starts=s->mock.starts;
    simulator_click(s,170,250); /* Wake over a station: it must not also activate it. */
    CHECK(s->controls.power==CONTROL_AWAKE && s->mock.starts==initial_starts);
    simulator_key(s,SDLK_SPACE,true); simulator_pump(s,INPUT_LONG_MS+30);
    CHECK(s->controls.power==CONTROL_SHUTDOWN_PREVIEW);
    simulator_key(s,SDLK_SPACE,false);
    CHECK(s->controls.power==CONTROL_SHUTDOWN_PREVIEW && s->mock.starts==initial_starts);
    CHECK(simulator_labels_fit(s->view.screen) && simulator_capture(s,directory,"u06-shutdown"));
    simulator_click(s,400,300);
    CHECK(s->controls.power==CONTROL_SHUTDOWN_PREVIEW); /* U24 cannot cancel shutdown by touch. */
    s->controls.power=CONTROL_AWAKE; ++s->controls.revision; s->view.dirty=true;
    radio_view_refresh(&s->view); /* Reset only the simulator fixture for later gates. */
    simulator_key(s,SDLK_SPACE,true);
    SDL_Event focus={0}; focus.type=SDL_WINDOWEVENT; focus.window.event=SDL_WINDOWEVENT_FOCUS_LOST;
    SDL_PushEvent(&focus); simulator_pump(s,30);
    simulator_key(s,SDLK_SPACE,false);
    CHECK(s->controls.power==CONTROL_AWAKE);
    simulator_pump(s,CONTROL_OVERLAY_MS+30);
    CHECK(!s->controls.volume_visible);
    s->mock.release_delay=350;
    simulator_click(s,170,250); simulator_pump(s,300);
    CHECK(s->player.status==PLAYER_PLAYING);
    initial_starts=s->mock.starts;
    simulator_click(s,170,250);
    CHECK(s->player.status==PLAYER_STOPPING && s->mock.starts==initial_starts);
    CHECK(simulator_labels_fit(s->view.screen) && simulator_capture(s,directory,"u07-stopping"));
    simulator_click(s,646,566);
    CHECK(s->view.page==PAGE_MUSIC && s->player.status==PLAYER_STOPPING);
    simulator_click(s,960,498);
    simulator_pump(s,500);
    CHECK(s->player.status==PLAYER_STOPPED && s->mock.starts==initial_starts);
    simulator_click(s,300,190); simulator_pump(s,300);
    CHECK(s->player.status==PLAYER_PLAYING);
    wifi_state_t wifi={0}; wifi_fixture_t wifi_fixture={0};
    wifi.count=4;
    for(unsigned i=0;i<wifi.count;++i) {
        char ssid[33]; snprintf(ssid,sizeof(ssid),"Rete di prova %02u",i);
        CHECK(wifi_decode_ssid(ssid,&wifi.networks[i]));
        wifi.networks[i].signal=-30-(int)i; wifi.networks[i].supported=i!=1;
    }
    snprintf(wifi.message,sizeof(wifi.message),"Seleziona una rete WPA2. 4 reti trovate.");
    radio_view_network_state(&s->view,NULL,&wifi,NULL); s->application.ports.wifi=(wifi_port_t){&wifi_fixture,wifi_request_fixture};
    simulator_pump(s,40);
    simulator_click(s,890,564); simulator_click(s,300,286);
    CHECK(s->view.wifi_list && simulator_labels_fit(s->view.screen));
    CHECK(simulator_capture(s,directory,"u13-wifi-networks"));
    unsigned before_drag=wifi_fixture.calls;
    simulator_drag(s,300,320,195);
    CHECK(!s->view.form.root && wifi_fixture.calls==before_drag);
    CHECK(lv_obj_get_scroll_y(s->view.wifi_list)>40);
    lv_obj_scroll_to_y(s->view.wifi_list,0,LV_ANIM_OFF);
    simulator_click(s,630,102); CHECK(wifi_fixture.action==WIFI_SCAN && wifi_fixture.calls==1);
    simulator_click(s,300,256); CHECK(!s->view.form.root); /* Unsupported network. */
    simulator_click(s,300,202); CHECK(s->view.form.root);
    lv_textarea_set_text(s->view.form.field,"U13-test-only");
    keyboard=lv_obj_get_child(s->view.form.root,-1);
    lv_obj_send_event(keyboard,LV_EVENT_READY,NULL); simulator_pump(s,40);
    CHECK(wifi_fixture.action==WIFI_CONNECT && !strcmp(wifi_fixture.password,"U13-test-only"));
    CHECK(!strcmp(wifi_fixture.network.ssid,"Rete di prova 00") && !s->view.form.root);
    lv_obj_scroll_to_y(s->view.wifi_list,50,LV_ANIM_OFF);
    s->view.dirty=true; simulator_pump(s,40);
    CHECK(lv_obj_get_scroll_y(s->view.wifi_list)==50);
    wifi.busy=true; radio_view_network_state(&s->view,NULL,&wifi,NULL); simulator_pump(s,40);
    unsigned requests=wifi_fixture.calls;
    simulator_click(s,630,102); CHECK(wifi_fixture.calls==requests);
    simulator_click(s,870,102); CHECK(s->view.wifi_forget_confirm);
    simulator_click(s,150,296); CHECK(wifi_fixture.action==WIFI_FORGET && !s->view.wifi_forget_confirm);
    wifi.busy=false; wifi.connected=true;
    snprintf(wifi.message,sizeof(wifi.message),"Connesso. IP e DNS verificati.");
    snprintf(wifi.address,sizeof(wifi.address),"192.0.2.123");
    snprintf(wifi.connected_ssid,sizeof(wifi.connected_ssid),"Rete di prova 00");
    radio_view_network_state(&s->view,NULL,&wifi,NULL); simulator_pump(s,40);
    CHECK(simulator_labels_fit(s->view.screen) && simulator_capture(s,directory,"u13-wifi-connected"));
    CHECK(s->player.status==PLAYER_PLAYING);
    wifi.connected=false; radio_view_network_state(&s->view,NULL,&wifi,NULL); simulator_pump(s,40);
    simulator_click(s,350,102); CHECK(s->view.wifi_edit && s->view.wifi_manual);
    CHECK(simulator_labels_fit(s->view.screen) && simulator_capture(s,directory,"r7-hidden-network"));
    simulator_click(s,250,156); CHECK(s->view.form.root);
    lv_textarea_set_text(s->view.form.field,"Rete nascosta");
    lv_obj_send_event(lv_obj_get_child(s->view.form.root,-1),LV_EVENT_READY,NULL); simulator_pump(s,40);
    CHECK(!strcmp(s->view.wifi_selected.ssid,"Rete nascosta") && s->view.wifi_selected.hidden);
    s->view.wifi_selected.security=WIFI_EAP; s->view.dirty=true; simulator_pump(s,40);
    CHECK(simulator_labels_fit(s->view.screen) && simulator_capture(s,directory,"r7-enterprise"));
    simulator_click(s,250,210); CHECK(s->view.wifi_selected.eap==WIFI_TTLS_PAP);
    simulator_click(s,750,210); CHECK(s->view.form.root);
    lv_textarea_set_text(s->view.form.field,"user@example.test");
    lv_obj_send_event(lv_obj_get_child(s->view.form.root,-1),LV_EVENT_READY,NULL); simulator_pump(s,40);
    CHECK(!strcmp(s->view.wifi_selected.identity,"user@example.test"));
    s->view.wifi_selected.security=WIFI_WEP; s->view.dirty=true; simulator_pump(s,40);
    CHECK(simulator_labels_fit(s->view.screen) && simulator_capture(s,directory,"r7-wep"));
    simulator_click(s,750,210); CHECK(s->view.wifi_selected.wep_index==1);
    simulator_click(s,870,102); CHECK(!s->view.wifi_edit);
    radio_view_network_state(&s->view,NULL,NULL,NULL); s->view.dirty=true; simulator_pump(s,40);
    bt_state_t bt={.available=true,.count=2}; bt_fixture_t bf={0};
    snprintf(bt.devices[0].path,128,"/org/bluez/hci0/dev_01_02_03_04_05_06");
    snprintf(bt.devices[0].name,96,"Beats Fit Pro"); snprintf(bt.devices[0].address,18,"01:02:03:04:05:06");
    snprintf(bt.devices[1].path,128,"/org/bluez/hci0/dev_01_02_03_04_05_07");
    snprintf(bt.devices[1].name,96,"01:02:03:04:05:07");
    snprintf(bt.message,160,"Stato aggiornato. Solo uscita A2DP; nessun avvio audio.");
    radio_view_network_state(&s->view,NULL,NULL,&bt);
    app_runtime_bind_bluetooth(&s->application,(bt_port_t){&bf,bt_request_fixture});
    s->view.page=PAGE_SETTINGS; s->view.dirty=true; simulator_pump(s,40);
    simulator_click(s,300,348); CHECK(s->view.detail==4 && s->view.bluetooth_list);
    unsigned bt_starts=s->mock.starts;
    CHECK(simulator_labels_fit(s->view.screen) && simulator_capture(s,directory,"u21-devices"));
    simulator_click(s,840,102); CHECK(bf.action==BT_SCAN && bf.calls==1);
    simulator_click(s,240,198); CHECK(!strcmp(s->view.bluetooth_selected,bt.devices[0].path));
    simulator_click(s,120,365); CHECK(bf.action==BT_PAIR && !strcmp(bf.path,bt.devices[0].path));
    bt.busy=true; bt.phase=BT_PAIRING; snprintf(bt.message,160,"Associazione in corso...");
    radio_view_network_state(&s->view,NULL,NULL,&bt); simulator_pump(s,40); unsigned bt_calls=bf.calls;
    simulator_click(s,375,365); CHECK(bf.calls==bt_calls);
    simulator_click(s,840,102); CHECK(bf.action==BT_CANCEL);
    simulator_click(s,100,566); CHECK(s->view.page==PAGE_HOME); /* Navigation remains responsive while backend waits. */
    s->view.page=PAGE_DETAIL; s->view.detail=4;
    bt.busy=false; bt.phase=BT_IDLE; snprintf(bt.message,160,"Stato aggiornato. Solo uscita A2DP; nessun avvio audio.");
    bt.devices[0].paired=true; bt.devices[0].resolved=true; bt.devices[0].sink=true;
    radio_view_network_state(&s->view,NULL,NULL,&bt); simulator_pump(s,40); simulator_click(s,375,365); CHECK(bf.action==BT_CONNECT);
    bt.devices[0].connected=true; bt.devices[0].pcm=true; radio_view_network_state(&s->view,NULL,NULL,&bt); simulator_pump(s,40);
    CHECK(simulator_labels_fit(s->view.screen) && simulator_capture(s,directory,"u21-connected"));
    simulator_click(s,620,365); CHECK(bf.action==BT_DISCONNECT);
    simulator_click(s,870,365); CHECK(s->view.bluetooth_forget_confirm);
    CHECK(simulator_labels_fit(s->view.screen) && simulator_capture(s,directory,"u21-forget-confirm"));
    simulator_click(s,440,307); CHECK(!s->view.bluetooth_forget_confirm && bf.action==BT_DISCONNECT);
    simulator_click(s,870,365); simulator_click(s,130,307); CHECK(bf.action==BT_FORGET && !strcmp(bf.path,bt.devices[0].path));
    bt.count=0; radio_view_network_state(&s->view,NULL,NULL,&bt); simulator_pump(s,40); CHECK(simulator_capture(s,directory,"u21-absent"));
    bt.available=false; snprintf(bt.message,160,"Servizio Bluetooth non disponibile.");
    radio_view_network_state(&s->view,NULL,NULL,&bt); simulator_pump(s,40); CHECK(simulator_labels_fit(s->view.screen) && simulator_capture(s,directory,"u21-unavailable"));
    CHECK(s->mock.starts==bt_starts && s->player.status==PLAYER_PLAYING);
    radio_view_network_state(&s->view,NULL,NULL,NULL);
    /* The official Web catalog is horizontally virtualized. */
    s->view.web=&s->web; s->application.ports.web=&s->web;
    s->application.ports.web_select=web_catalog_select;
    s->view.page=PAGE_RADIO; s->view.radio_tab=RADIO_WEB; s->view.dirty=true; simulator_pump(s,40);
    station_carousel_t *web_row=&s->view.station_carousel;
    CHECK(s->web.count>1000 && web_row->track && web_row->count==s->web.count);
    CHECK(lv_obj_get_child_count(web_row->track)==STATION_CARD_SLOTS+1);
    CHECK(!simulator_find_label(s->view.screen,"Esplora") && !simulator_find_label(s->view.screen,"Filtri"));
    CHECK(simulator_capture(s,directory,"radio-unificata"));
    unsigned web_starts=s->mock.starts;
    int32_t fm_scroll=s->view.station_scroll[RADIO_FM];
    simulator_pointer_event(s,SDL_MOUSEBUTTONDOWN,660,258); simulator_pump(s,35);
    for(int x=640;x>=280;x-=20) {
        SDL_Event move={0}; move.type=SDL_MOUSEMOTION;
        move.motion.windowID=s->window_id; move.motion.state=SDL_BUTTON_LMASK;
        move.motion.x=x; move.motion.y=258;
        SDL_PushEvent(&move); simulator_pump(s,20);
    }
    simulator_pointer_event(s,SDL_MOUSEBUTTONUP,280,258); simulator_pump(s,500);
    CHECK(web_row->scroll>0 && s->mock.starts==web_starts && s->view.station_scroll[RADIO_FM]==fm_scroll);
    int32_t web_scroll=web_row->scroll;
    s->view.dirty=true; simulator_pump(s,40);
    CHECK(web_row->scroll==web_scroll);
    simulator_click(s,91,104);
    CHECK(s->view.carousel_source==RADIO_FM && s->mock.starts==web_starts);
    simulator_click(s,398,104);
    CHECK(s->view.carousel_source==RADIO_WEB && web_row->scroll==web_scroll && s->mock.starts==web_starts);
    radio_view_input(&s->view,INPUT_NAVIGATE,(int)s->web.count,lv_tick_get()); simulator_pump(s,40);
    CHECK(s->view.focus[RADIO_WEB]==s->web.count-1);
    bool last_card=false;
    for(unsigned i=0;i<STATION_CARD_SLOTS;++i)
        if(!lv_obj_has_flag(web_row->cards[i].body,LV_OBJ_FLAG_HIDDEN) &&
           web_row->cards[i].index==s->web.count-1) last_card=true;
    CHECK(last_card);
    web_catalog_t absent={.status=WEB_ABSENT};
    s->view.web=&absent; s->application.ports.web=&absent; s->view.dirty=true; simulator_pump(s,40);
    CHECK(!web_row->track && simulator_capture(s,directory,"u14-absent"));
    absent.status=WEB_INVALID; s->view.dirty=true; simulator_pump(s,40);
    CHECK(!web_row->track && simulator_capture(s,directory,"u14-invalid"));
    absent.status=WEB_EMPTY; s->view.dirty=true; simulator_pump(s,40);
    CHECK(!web_row->track && simulator_capture(s,directory,"u14-empty"));

    player_stop(&s->player,lv_tick_get()); simulator_pump(s,400);
    s->mock.release_delay=100;
    web_station_t station={.id="test",.name="Radio Rock Roma",.url="http://127.0.0.1/live",.codec="MP3"};
    web_catalog_t fixture={.stations=&station,.count=1,.status=WEB_READY};
    s->view.web=&fixture; s->application.ports.web=&fixture; s->view.web_real=true;
    s->view.station_scroll[RADIO_WEB]=web_row->scroll=0; s->view.dirty=true; simulator_pump(s,40);
    unsigned before=s->mock.starts;
    simulator_click(s,282,212);
    CHECK(s->view.personal.favorites[RADIO_WEB].count==1 && s->mock.starts==before);
    radio_view_prepare_web_catalog_change(&s->view);
    fixture.count=0;
    lv_obj_send_event(web_row->cards[0].body,LV_EVENT_CLICKED,NULL);
    lv_obj_send_event(web_row->track,LV_EVENT_SCROLL,NULL);
    CHECK(s->mock.starts==before);
    s->view.dirty=true; simulator_pump(s,40);
    CHECK(!web_row->track && s->view.personal.favorites[RADIO_WEB].count==1);
    fixture.count=1; s->view.dirty=true; simulator_pump(s,40);
    CHECK(web_row->cards[0].favorite);
    CHECK(!strncmp(lv_label_get_text(web_row->cards[0].name),"Radio",5));
    simulator_click(s,170,250);
    CHECK(fixture.has_selection && s->player.status==PLAYER_STARTING);
    s->player.progress=AUDIO_CONNECTED; ++s->player.revision; simulator_pump(s,10);
    CHECK(simulator_capture(s,directory,"u15-connected"));
    s->player.progress=AUDIO_BUFFERING; ++s->player.revision; simulator_pump(s,10);
    CHECK(simulator_capture(s,directory,"u15-buffering"));
    simulator_click(s,960,498); simulator_pump(s,150); CHECK(s->player.status==PLAYER_STOPPED);
    simulator_click(s,170,250); simulator_pump(s,350); CHECK(s->player.status==PLAYER_PLAYING);
    CHECK(simulator_capture(s,directory,"u15-playing"));
    /* Leave playback active: main must await asynchronous release on close. */
    SDL_Event close={0}; close.type=SDL_QUIT;
    SDL_PushEvent(&close);
    CHECK(atomic_load(&quit_requested));
    printf("PASS: %u SDL/LVGL checks, RGB565, navigation, async mock, stop, DAB, errors, close\n",checks);
#undef CHECK
    return 0;
}
