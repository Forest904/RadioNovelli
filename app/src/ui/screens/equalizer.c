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
    ui_text(body,"Equalizzatore",0,8,485,&radio_font_28,UI_INK);
    const char *saved=v->save_state==UI_SAVE_UNCONFIRMED?"Salvataggio curve non confermato":
        v->save_state==UI_SAVE_RUNNING || v->save_state==UI_SAVE_DIRTY?"Salvataggio curve in corso…":"";
    if(*saved) ui_text(body,saved,516,13,454,&radio_font_18,UI_MUTED);
    for(unsigned i=0;i<EQ_OUTPUT_COUNT;++i) {
        lv_obj_t *profile=ui_button(body,profiles[i],(int)i*162,50,154,44,
            v->eq_profile==(eq_output_t)i,screen_on_action,EQ_VIEW_SPEAKER+i);
        lv_obj_set_style_text_font(lv_obj_get_child(profile,0),&radio_font_18,0);
    }
    for(unsigned i=0;i<EQ_BANDS;++i) {
        int x=8+(int)i*96;
        ui_text(body,names[i],x,104,90,&radio_font_18,UI_INK);
        int gain=v->eq.curve[v->eq_profile].db[i];
        lv_obj_t *slider=screen_radio_slider(body,140,2*EQ_GAIN_LIMIT_DB,
            eq_slider_position(gain),eq_slider_event,v);
        lv_obj_set_pos(slider,x+23,140);
        lv_obj_set_size(slider,20,115);
        v->eq_sliders[i]=slider;
        v->eq_labels[i]=ui_text(body,"",x,264,90,&radio_font_18,UI_INK);
        lv_label_set_text_fmt(v->eq_labels[i],"%d dB",gain);
    }
    screen_btn(body,"Azzera",0,288,190,42,false,EQ_RESET);
    personal_presets_render(v,body);
    const char *status="FM/DAB: scegli la curva prima di Play";
    if(v->player.status==PLAYER_PLAYING) {
        switch(v->player.source) {
        case RADIO_FM: case RADIO_DAB:
            status=v->tuner_pcm_active?"FM/DAB: percorso PCM di collaudo":"FM/DAB: curva al prossimo Play";
            break;
        case RADIO_SD: status="microSD: uscita automatica"; break;
        case RADIO_BROWSER: status="Browser: uscita automatica, EQ escluso"; break;
        case RADIO_CD: status="CD: scelta applicata durante Play"; break;
        default: status="Web: scelta applicata durante Play"; break;
        }
    }
    ui_text(body,status,0,336,470,&radio_font_18,UI_MUTED);
}
