#include "src/ui/screens/internal.h"

static void eq_slider_event(lv_event_t *event)
{
    radio_view_t *v=lv_event_get_user_data(event);
    lv_obj_t *slider=lv_event_get_target_obj(event);
    for(unsigned i=0;i<EQ_BANDS;++i) if(v->eq_sliders[i]==slider) {
        int gain=eq_slider_gain(lv_slider_get_value(slider));
        v->eq.curve[v->eq_profile].db[i]=(int8_t)gain;
        lv_label_set_text_fmt(v->eq_labels[i],"%d dB",gain);
        app_runtime_equalizer(v->application,v->eq);
        v->dirty=true;
        break;
    }
}
void screen_audio_settings(radio_view_t *v,lv_obj_t *body)
{
    bool external=v->eq.route==3;
    bool wired=v->sensed_jack || v->manual_jack;
    bool tuner=v->player.status==PLAYER_PLAYING &&
        (v->player.source==RADIO_FM || v->player.source==RADIO_DAB);
    bool accessory=wired || (v->bt_ready && !tuner);
    screen_btn(body,!external && accessory?"Speaker interni   -   Al ritorno":"Speaker interni",
        0,94,450,46,!external && !accessory,EQ_SPEAKER);
    screen_btn(body,external && accessory?"Speaker esterni   -   Al ritorno":"Speaker esterni",
        0,148,450,46,external && !accessory,EQ_AUTO);
    screen_btn(body,v->jack_detect?(wired?"Cuffie jack   -   Inserite":"Cuffie jack   -   Scollegate"):
        "Cuffie jack   -   Manuale",0,202,450,46,wired,EQ_WIRED_PROFILE);
    lv_obj_t *bt=ui_button(body,v->bt_ready?"Bluetooth   -   Connesso":"Bluetooth   -   Non connesso",
        0,256,450,46,v->bt_ready && !wired && !tuner,screen_on_action,EQ_BT);
    if(!v->bt_ready) lv_obj_add_state(bt,LV_STATE_DISABLED);
    const char *active=v->player.status!=PLAYER_PLAYING?"Ascolto fermo":
        v->output_state==AUDIO_OUTPUT_BT_ACTIVE?"In uso: Bluetooth":
        v->output_state==AUDIO_OUTPUT_BT_ERROR?"Errore Bluetooth":
        v->output_state==AUDIO_OUTPUT_EXTERNAL?"In uso: speaker esterni":
        v->output_state==AUDIO_OUTPUT_JACK?"In uso: cuffie jack":
        v->output_state==AUDIO_OUTPUT_INTERNAL?"In uso: speaker interni":"";
    ui_text(body,active,0,305,465,&radio_font_18,UI_INK);
}
void screen_equalizer_settings(radio_view_t *v,lv_obj_t *body)
{
    static const char *const names[]={"80 Hz","250 Hz","1 kHz","4 kHz","10 kHz"};
    static const char *const profiles[]={"Speaker","Cuffie cablate","Bluetooth"};
    personal_presets_render(v,body);
    const eq_factory_t *preset=eq_factory(eq_identify(&v->eq));
    ui_text(body,v->eq_comparing?"Confronto: Naturale":preset?preset->name:"Personalizzata",
            400,6,315,&radio_font_21,UI_INK);
    bool playing=v->player.status==PLAYER_PLAYING;
    bool browser=playing && v->player.source==RADIO_BROWSER;
    bool analog=playing && (v->player.source==RADIO_FM || v->player.source==RADIO_DAB) &&
        !v->tuner_pcm_active;
    const char *active=!playing?"Ascolto fermo":
        v->output_state==AUDIO_OUTPUT_BT_ACTIVE?"In uso: Bluetooth":
        v->output_state==AUDIO_OUTPUT_JACK?"In uso: cuffie":
        v->output_state==AUDIO_OUTPUT_EXTERNAL?"Speaker esterni":
        v->output_state==AUDIO_OUTPUT_INTERNAL?"Speaker interni":"Uscita in attesa";
    ui_text(body,active,720,8,250,&radio_font_18,UI_MUTED);
    for(unsigned i=0;i<EQ_OUTPUT_COUNT;++i) {
        lv_obj_t *profile=ui_button(body,profiles[i],400+(int)i*192,50,182,44,
            v->eq_profile==(eq_output_t)i,screen_on_action,EQ_VIEW_SPEAKER+i);
        lv_obj_set_style_text_font(lv_obj_get_child(profile,0),&radio_font_18,0);
    }
    for(unsigned i=0;i<EQ_BANDS;++i) {
        int x=414+(int)i*113;
        ui_text(body,names[i],x,104,90,&radio_font_18,UI_INK);
        int gain=v->eq.curve[v->eq_profile].db[i];
        lv_obj_t *slider=screen_radio_slider(body,140,2*EQ_GAIN_LIMIT_DB,
            eq_slider_position(gain),eq_slider_event,v);
        lv_obj_set_pos(slider,x+23,140);
        lv_obj_set_size(slider,20,98);
        lv_obj_set_style_pad_all(slider,9,LV_PART_KNOB);
        lv_obj_set_ext_click_area(slider,18);
        v->eq_sliders[i]=slider;
        v->eq_labels[i]=ui_text(body,"",x,250,90,&radio_font_18,UI_INK);
        lv_label_set_text_fmt(v->eq_labels[i],"%d dB",gain);
    }
    lv_obj_t *compare=ui_button(body,v->eq_comparing?"Torna alla curva":"Confronta",
                                 400,280,275,44,v->eq_comparing,screen_on_action,EQ_COMPARE);
    if(!playing || browser) {
        lv_obj_add_state(compare,LV_STATE_DISABLED);
        lv_obj_set_style_opa(compare,LV_OPA_50,LV_STATE_DISABLED);
    }
    screen_btn(body,"Ripristina",688,280,278,44,false,EQ_RESET);
    const char *status=v->save_state==UI_SAVE_UNCONFIRMED?"Salvataggio curve non confermato":
        browser?"Browser: EQ escluso":v->eq_state==EQ_FAILED?"Errore nel filtro audio":
        v->save_state==UI_SAVE_RUNNING || v->save_state==UI_SAVE_DIRTY?"Salvataggio curve in corso…":
        !playing?"Le curve saranno usate al prossimo ascolto":
        analog?"FM/DAB: percorso analogico":
        v->eq_state==EQ_RUNNING?"Curva applicata al flusso PCM":"Applicazione in attesa";
    ui_text(body,status,400,331,570,&radio_font_18,UI_MUTED);
}
