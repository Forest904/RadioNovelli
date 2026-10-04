#include "services/mock_catalog.h"
static const radio_item_t fm[] = {{"FM 87,9","87,9 MHz"},{"R1","87,6 MHz"},{"FM 99,6","99,6 MHz"}};
static const radio_item_t web[] = {{"Radio Ambiente","Radio Web"},{"Jazz di sera","Radio Web"},{"Notizie","Radio Web"}};
static const radio_item_t cd[] = {{"Traccia 1","03:42"},{"Traccia 2","04:08"},{"Traccia 3","05:16"}};
static const radio_item_t sd[] = {{"Luce del mattino","Acustica / luce.mp3"},{"Passeggiata","Viaggi / passeggiata.wav"},{"Orizzonti","orizzonti.mp3"}};
const radio_catalog_t *mock_catalog(void)
{
    static const radio_catalog_t catalog = {.sources = {
        [RADIO_FM]={fm,3}, [RADIO_DAB]={NULL,0}, [RADIO_WEB]={web,3},
        [RADIO_CD]={cd,3}, [RADIO_SD]={sd,3}
    }};
    return &catalog;
}
