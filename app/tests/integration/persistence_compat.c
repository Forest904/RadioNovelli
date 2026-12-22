/* Compile separately against each release to exercise the real on-disk ABI. */
#ifdef RADIO_BEFORE_MOVE
#include "platform/personal_store.h"
#else
#include "src/platform/storage/personal_store.h"
#endif
#include <assert.h>
#include <stdlib.h>
#include <string.h>

int main(int argc,char **argv)
{
    assert(argc==3 || argc==4);
    radio_preferences_t preferences;
    personal_t records={0};
    eq_preset_t preset={.name="Test"};
    const char *path=argv[1];
    int gain=atoi(argv[2]);
    for(unsigned output=0;output<EQ_OUTPUT_COUNT;++output)
        for(unsigned band=0;band<EQ_BANDS;++band)
            preset.curve[output].db[band]=(gain+6+output+band)%13-6;
    if(argc==4) {
        radio_preferences_default(&preferences);
        preferences.volume=(unsigned)(gain+50);
        memcpy(preferences.eq.curve,preset.curve,sizeof preset.curve);
        assert(radio_preferences_save_main(path,&preferences)==PERSIST_RECORD_SAVED);
        assert(radio_preferences_save_eq(path,&preferences.eq)==PERSIST_RECORD_SAVED);
        eq_preset_add(&records.presets,&preset);
        assert(personal_store_save(path,PERSONAL_PRESETS,&records));
    } else {
        assert(radio_preferences_load_status(path,&preferences)==PERSIST_READ_VALID);
        assert(preferences.volume==(unsigned)(gain+50));
        assert(!memcmp(preferences.eq.curve,preset.curve,sizeof preset.curve));
        assert(personal_store_load(path,PERSONAL_PRESETS,&records)==PERSIST_READ_VALID);
        assert(records.presets.count==1 && !memcmp(records.presets.entries,&preset,sizeof preset));
    }
}
