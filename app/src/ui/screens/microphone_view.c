#include "src/ui/screens/microphone_view.h"
#include "src/ui/theme/theme.h"
#include <math.h>
#include <stdio.h>
enum { SOURCE=1, GAIN, FILTER, RECORD, PLAY, STOP_MIC, PREV, NEXT, REFRESH };
bool microphone_view_blocks(const radio_view_t *v)
{ return app_runtime_capture_transition(v->application,SERVICE_MICROPHONE).operation || v->microphone_status.busy || !v->microphone_status.safe; }
void microphone_view_stop(radio_view_t *v)
{
    app_runtime_microphone_cancel(v->application);
    v->dirty=true;
}
static void action(lv_event_t *e)
{
    radio_view_t *v=lv_obj_get_user_data(lv_obj_get_screen(lv_event_get_target_obj(e)));
    unsigned a=(unsigned)(uintptr_t)lv_event_get_user_data(e);
    bool busy=microphone_view_blocks(v);
    if(a==STOP_MIC) { microphone_view_stop(v); return; }
    if(busy) return;
    switch(a) {
    case SOURCE: v->microphone_source=(v->microphone_source+1)%3; break;
    case GAIN: v->microphone_boost=!v->microphone_boost; break;
    case FILTER: v->microphone_filter=!v->microphone_filter; break;
    case PREV: if(v->microphone_selected) --v->microphone_selected; break;
    case NEXT: if(v->microphone_selected+1<v->microphone_status.count) ++v->microphone_selected; break;
    case REFRESH:
        (void)app_runtime_microphone_refresh(v->application);
        break;
    case RECORD: case PLAY:
        if(!v->microphone_available || app_runtime_resource_active(v->application,SERVICE_CAMERA)) break;
        if(a==PLAY && !v->microphone_status.count) break;
        (void)app_runtime_capture_wait(v->application,SERVICE_MICROPHONE,
            (app_capture_transition_t){.operation=a==RECORD?1:2,
                .source=v->microphone_source,.boost=v->microphone_boost,.filter=v->microphone_filter,
                .item=v->microphone_selected<v->microphone_status.count?
                    v->microphone_status.records[v->microphone_selected].id:0},lv_tick_get());
        break;
    }
    v->dirty=true;
}
static lv_obj_t *button(lv_obj_t *p,const char *s,int x,int y,int w,unsigned a,bool disabled)
{
    lv_obj_t *b=ui_button(p,s,x,y,w,44,false,action,a);
    if(disabled) lv_obj_add_state(b,LV_STATE_DISABLED);
    return b;
}
void microphone_view_render(radio_view_t *v,lv_obj_t *body)
{
    mic_snapshot_t *s=&v->microphone_status; bool busy=microphone_view_blocks(v);
    char text[256];
    ui_text(body,"Microfono",0,0,380,&radio_font_28,UI_INK);
    ui_text(body,s->persistent?"Archivio conservato dopo lo spegnimento":"Collaudo: registrazioni in RAM, esportare prima di spegnere",390,5,580,&radio_font_18,UI_MUTED);
    snprintf(text,sizeof(text),"Sorgente: %s",mic_source_name(v->microphone_source));
    button(body,text,0,42,440,SOURCE,busy);
    button(body,v->microphone_boost?"Preamplificatore +20 dB":"Preamplificatore 0 dB",452,42,300,GAIN,busy);
    button(body,v->microphone_filter?"Filtro DC attivo":"Filtro DC spento",764,42,212,FILTER,busy);
    ui_text(body,app_runtime_capture_transition(v->application,SERVICE_MICROPHONE).operation?"Attesa rilascio audio e scansione FM":s->message,0,96,976,&radio_font_18,UI_INK);
    const mic_level_t *levels=s->levels;
    snprintf(text,sizeof(text),"%u / 10 s   Picco L %.1f / R %.1f dBFS   Offset L %.0f / R %.0f   Saturi %u / %u",
        s->elapsed,20*log10(fmax(1,levels[0].peak)/32768),20*log10(fmax(1,levels[1].peak)/32768),
        levels[0].dc,levels[1].dc,levels[0].clipped,levels[1].clipped);
    ui_text(body,text,0,124,976,&radio_font_18,UI_INK);
    button(body,"Registra 10 secondi",0,158,320,RECORD,busy || !v->microphone_available || s->count==MIC_MAX);
    button(body,"Stop",332,158,210,STOP_MIC,!busy);
    button(body,"Rileggi archivio",554,158,240,REFRESH,busy);
    snprintf(text,sizeof(text),"%u / %u file",s->count,MIC_MAX); ui_text(body,text,810,170,160,&radio_font_18,UI_MUTED);
    if(s->count) {
        if(v->microphone_selected>=s->count) v->microphone_selected=s->count-1;
        mic_record_t *r=&s->records[v->microphone_selected];
        snprintf(text,sizeof(text),"Registrazione %u - %s - %.1f s",r->id,mic_source_name(r->source),(double)r->frames/MIC_RATE);
        ui_text(body,text,0,218,976,&radio_font_21,UI_INK);
        button(body,"Precedente",0,250,200,PREV,busy || !v->microphone_selected);
        button(body,"Successiva",212,250,200,NEXT,busy || v->microphone_selected+1>=s->count);
        button(body,"Ascolta sugli speaker",424,250,370,PLAY,busy);
        snprintf(text,sizeof(text),"SHA-256 %.16s...  |  %u file esclusi",r->hash,s->rejected);
        ui_text(body,text,0,306,976,&radio_font_18,UI_MUTED);
    } else ui_text(body,"Nessuna registrazione verificata nell'archivio",0,228,976,&radio_font_21,UI_MUTED);
    ui_text(body,"Ascolto con offset rimosso. J18+J19: canali separati; la voce va confermata all'ascolto.",0,338,976,&radio_font_18,UI_MUTED);
}
