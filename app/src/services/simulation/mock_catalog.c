#include "src/services/simulation/mock_catalog.h"
static const radio_item_t fm[] = {
    {.title="FM 87,9",.detail="87,9 MHz",.frequency_khz=87900},
    {.title="R1",.detail="87,6 MHz",.frequency_khz=87600},
    {.title="FM 98,7",.detail="98,7 MHz",.frequency_khz=98700}};
static const radio_item_t web[] = {
    {.title="Radio Ambiente",.detail="Radio Web"},
    {.title="Jazz di sera",.detail="Radio Web"},
    {.title="Notizie",.detail="Radio Web"}};
static const radio_item_t cd[] = {
    {.title="Traccia 1",.detail="03:42"},
    {.title="Traccia 2",.detail="04:08"},
    {.title="Traccia 3",.detail="05:16"}};
static const radio_item_t sd[] = {
    {.title="Luce del mattino",.detail="Acustica / luce.mp3"},
    {.title="Passeggiata",.detail="Viaggi / passeggiata.wav"},
    {.title="Orizzonti",.detail="orizzonti.mp3"}};
const radio_catalog_t *mock_catalog(void)
{
    static const radio_catalog_t catalog = {.sources = {
        [RADIO_FM]={fm,3}, [RADIO_DAB]={NULL,0}, [RADIO_WEB]={web,3},
        [RADIO_CD]={cd,3}, [RADIO_SD]={sd,3}
    }};
    return &catalog;
}
