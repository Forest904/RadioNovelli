#include "src/ui/screens/internal.h"

void screen_home(lv_obj_t *body,radio_view_t *v)
{
    ui_text(body,"Scegli una sorgente",0,0,900,&radio_font_28,UI_INK);
    ui_text(body,"Tocca per esplorare",0,42,900,&radio_font_21,UI_MUTED);
    for(unsigned col=0;col<2;++col) {
        int x=(int)col*500;
        lv_obj_t *card=ui_panel(body,x,92,476,224,UI_SURFACE);
        lv_obj_set_style_radius(card,16,0);
        lv_obj_set_style_border_width(card,1,0);
        lv_obj_set_style_border_color(card,lv_color_hex(UI_LINE),0);
        screen_btn(card,col?"♫  Musica":"◉  Radio",20,18,436,56,false,col?GO_MUSIC:GO_RADIO);
        ui_text(card,col?"CD e microSD":"FM, DAB e Web",24,92,400,&radio_font_21,UI_MUTED);
        if(col) {
            screen_btn(card,"CD/DVD",20,152,206,48,false,TAB_BASE+RADIO_CD);
            screen_btn(card,"microSD",240,152,216,48,false,TAB_BASE+RADIO_SD);
        } else {
            screen_btn(card,"FM",20,152,132,48,false,TAB_BASE+RADIO_FM);
            screen_btn(card,"DAB",164,152,144,48,false,TAB_BASE+RADIO_DAB);
            screen_btn(card,"Web",320,152,136,48,false,TAB_BASE+RADIO_WEB);
        }
    }
    ui_text(body,"Aprire una sorgente non avvia la riproduzione.",0,318,976,&radio_font_18,UI_MUTED);
    if(v->resume_available) screen_btn(body,"Riprendi ultima pagina (senza audio)",0,378,530,52,false,GO_RESUME);
}
