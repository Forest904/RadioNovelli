#include "src/ui/widgets/country_flag.h"

extern const unsigned char radio_flag_data[];
extern const unsigned int radio_flag_data_size;

static unsigned country_index(const unsigned char *code)
{
    if(code[0]<'A' || code[0]>'Z' || code[1]<'A' || code[1]>'Z') return 676;
    return (unsigned)(code[0]-'A')*26+(unsigned)(code[1]-'A');
}

const lv_image_dsc_t *ui_country_flag(const char *code)
{
    static lv_image_dsc_t flags[676];
    static bool loaded;
    if(!loaded) {
        size_t offset=0;
        while(radio_flag_data_size-offset>=4) {
            const unsigned char *entry=radio_flag_data+offset;
            unsigned index=country_index(entry);
            unsigned size=entry[2]|((unsigned)entry[3]<<8);
            offset+=4;
            if(size>radio_flag_data_size-offset) break;
            if(index<676 && size>=33) {
                flags[index]=(lv_image_dsc_t){
                    .header={.magic=LV_IMAGE_HEADER_MAGIC,.cf=LV_COLOR_FORMAT_RAW_ALPHA,.w=26,.h=18},
                    .data_size=size,.data=radio_flag_data+offset,
                };
            }
            offset+=size;
        }
        loaded=true;
    }
    if(!code || !code[0] || !code[1] || code[2]) return NULL;
    unsigned index=country_index((const unsigned char *)code);
    return index<676 && flags[index].data_size?&flags[index]:NULL;
}
