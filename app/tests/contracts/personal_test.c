#define _GNU_SOURCE
#include "src/application/persistence/radio_favorites.h"
#include "src/core/player/fm_request.h"
#include "src/platform/storage/personal_store.h"
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static unsigned sync_failure;
static bool disk_full;
int __real_fsync(int fd);
ssize_t __real_write(int fd,const void *data,size_t size);
int __wrap_fsync(int fd)
{
    if(sync_failure && !--sync_failure) { errno=EIO; return -1; }
    return __real_fsync(fd);
}
ssize_t __wrap_write(int fd,const void *data,size_t size)
{
    if(disk_full) { errno=ENOSPC; return -1; }
    return __real_write(fd,data,size);
}

static void catalog_changes(void)
{
    static const radio_item_t fm[]={{"FM","",87600}};
    static const radio_item_t dab[]={{"DAB 1","",0},{"DAB 2","",0}};
    static const uint8_t original[][DAB_FINGERPRINT_SIZE]={{1},{2}};
    static const uint8_t reordered[][DAB_FINGERPRINT_SIZE]={{2},{1}};
    web_station_t stations[]={{.id="web-1",.name="Originale",.url="https://first.example"}};
    web_catalog_t web={.stations=stations,.count=1};
    radio_catalog_t radio={.sources={{fm,1},{dab,2}}};
    favorite_catalog_t catalog={.radio=&radio,.web=&web,.dab=original,.dab_count=2};
    favorite_t entry;
    unsigned item,frequency;
    int direction;
    const char *name;
    assert(favorite_capture(catalog,RADIO_FM,0,0,NULL,&entry));
    radio.sources[RADIO_FM].count=0;
    assert(favorite_resolve(catalog,RADIO_FM,&entry,&item,&name)==FAVORITE_AVAILABLE);
    assert(fm_request_decode(item,&frequency,&direction) && frequency==87600 && direction==0);
    assert(favorite_capture(catalog,RADIO_FM,0,98700,"RDS prova",&entry));
    assert(!strcmp(entry.label,"RDS prova"));
    assert(favorite_capture(catalog,RADIO_DAB,0,0,NULL,&entry));
    assert(favorite_resolve(catalog,RADIO_DAB,&entry,&item,&name)==FAVORITE_DAB_UNVERIFIED);
    catalog.dab_verified=true;
    catalog.dab=reordered;
    assert(favorite_resolve(catalog,RADIO_DAB,&entry,&item,&name)==FAVORITE_AVAILABLE && item==1);
    catalog.dab_count=1;
    assert(favorite_resolve(catalog,RADIO_DAB,&entry,&item,&name)==FAVORITE_MISSING);
    catalog.dab_count=0;
    assert(!favorite_capture(catalog,RADIO_DAB,0,0,NULL,&entry));
    assert(favorite_capture(catalog,RADIO_WEB,0,0,NULL,&entry));
    web.count=0;
    assert(favorite_resolve(catalog,RADIO_WEB,&entry,&item,&name)==FAVORITE_MISSING);
    assert(!strcmp(entry.label,"Originale"));
    web.count=1;
    stations[0].name="Aggiornata"; stations[0].url="https://new.example";
    assert(favorite_resolve(catalog,RADIO_WEB,&entry,&item,&name)==FAVORITE_AVAILABLE);
    assert(!strcmp(name,"Aggiornata") && !strcmp(web.stations[item].url,"https://new.example"));
}

static void operations(void)
{
    favorite_list_t list={0};
    favorite_t entry={.label="FM"};
    for(unsigned i=0;i<FAVORITES_MAX;++i) {
        entry.khz=87500+50*i;
        assert(favorite_add(&list,RADIO_FM,&entry)==PERSONAL_ADDED);
    }
    assert(favorite_add(&list,RADIO_FM,&entry)==PERSONAL_DUPLICATE);
    entry.khz+=50;
    assert(favorite_add(&list,RADIO_FM,&entry)==PERSONAL_FULL);
    assert(favorite_move(&list,0,1) && list.entries[0].khz==87550);
    assert(!favorite_move(&list,0,-1));
    assert(favorite_remove(&list,1) && list.count==FAVORITES_MAX-1);

    eq_preset_list_t presets={0};
    eq_preset_t preset={.name="Test",.curve={{{1,2,3,4,5}},{{-2}},{{6}}}};
    eq_preferences_t preferences={.route=3};
    assert(eq_preset_add(&presets,&preset)==PERSONAL_ADDED);
    assert(eq_preset_add(&presets,&preset)==PERSONAL_DUPLICATE);
    eq_preset_apply(&preferences,&preset);
    assert(!memcmp(preferences.curve,preset.curve,sizeof(preset.curve)) && preferences.route==3);
    for(unsigned i=1;i<EQ_PRESETS_MAX;++i) {
        snprintf(preset.name,sizeof(preset.name),"Preset %u",i);
        assert(eq_preset_add(&presets,&preset)==PERSONAL_ADDED);
    }
    strcpy(preset.name,"Extra");
    assert(eq_preset_add(&presets,&preset)==PERSONAL_FULL);
    assert(eq_preset_remove(&presets,0) && presets.count==EQ_PRESETS_MAX-1);
}

static void remove_fixture(const char *directory)
{
    static const char *const files[]={"favorites.v1","favorites.v1.previous","eq-presets.v1","eq-presets.v1.previous",
        "preferences.v1","preferences.v1.previous","equalizer.v1","equalizer.v1.previous"};
    int dir=open(directory,O_DIRECTORY|O_RDONLY);
    assert(dir>=0);
    for(unsigned i=0;i<sizeof(files)/sizeof(files[0]);++i) assert(!unlinkat(dir,files[i],0) || errno==ENOENT);
    char temp[64];
    snprintf(temp,sizeof(temp),".favorites.v1.%ld.tmp",(long)getpid());
    assert(!unlinkat(dir,temp,0) || errno==ENOENT);
    assert(!close(dir) && !rmdir(directory));
}

static void faults(unsigned fail_sync,bool full,unsigned expected_count)
{
    char directory[]="/tmp/radio-personal-fault.XXXXXX";
    assert(mkdtemp(directory));
    personal_t value={0},loaded={0};
    favorite_t entry={.label="FM",.khz=87500};
    assert(favorite_add(&value.favorites[RADIO_FM],RADIO_FM,&entry)==PERSONAL_ADDED);
    assert(personal_store_save(directory,PERSONAL_FAVORITES,&value));
    entry.khz=87550;
    assert(favorite_add(&value.favorites[RADIO_FM],RADIO_FM,&entry)==PERSONAL_ADDED);
    sync_failure=fail_sync; disk_full=full;
    assert(!personal_store_save(directory,PERSONAL_FAVORITES,&value));
    sync_failure=0; disk_full=false;
    assert(personal_store_load(directory,PERSONAL_FAVORITES,&loaded)==PERSIST_READ_VALID);
    assert(loaded.favorites[RADIO_FM].count==expected_count);
    if(expected_count==2) {
        char file[128];
        snprintf(file,sizeof(file),"%s/favorites.v1",directory);
        int fd=open(file,O_WRONLY|O_TRUNC);
        assert(fd>=0 && !close(fd));
        assert(personal_store_load(directory,PERSONAL_FAVORITES,&loaded)==PERSIST_READ_PREVIOUS);
        assert(loaded.favorites[RADIO_FM].count==1);
    }
    remove_fixture(directory);
}

static void preference_faults(unsigned fail_sync,bool full,persist_record_result_t expected,
                              unsigned expected_volume)
{
    char directory[]="/tmp/radio-preference-fault.XXXXXX";
    assert(mkdtemp(directory));
    radio_preferences_t value,loaded;
    radio_preferences_default(&value);
    assert(radio_preferences_save_main(directory,&value)==PERSIST_RECORD_SAVED);
    value.volume=70;
    sync_failure=fail_sync; disk_full=full;
    assert(radio_preferences_save_main(directory,&value)==expected);
    sync_failure=0; disk_full=false;
    assert(radio_preferences_load(directory,&loaded) && loaded.volume==expected_volume);
    char temp[128];
    snprintf(temp,sizeof(temp),"%s/.preferences.v1.%ld.tmp",directory,(long)getpid());
    assert(!unlink(temp) || errno==ENOENT);
    remove_fixture(directory);
}

static void persistence(void)
{
    char directory[]="/tmp/radio-personal-state.XXXXXX";
    assert(mkdtemp(directory));
    personal_t value={0},loaded={0};
    radio_preferences_t legacy;
    radio_preferences_default(&legacy);
    legacy.eq.route=3;
    legacy.eq.curve[EQ_WIRED].db[0]=-5;
    assert(radio_preferences_save_main(directory,&legacy)==PERSIST_RECORD_SAVED);
    assert(radio_preferences_save_eq(directory,&legacy.eq)==PERSIST_RECORD_SAVED);
    assert(personal_store_load(directory,PERSONAL_FAVORITES,&loaded)==PERSIST_READ_MISSING);
    assert(personal_store_load(directory,PERSONAL_PRESETS,&loaded)==PERSIST_READ_MISSING);
    favorite_t fm={.label="FM",.khz=87500};
    favorite_t dab={.label="DAB",.dab={92}};
    favorite_t web={.label="Radio Web",.web="stable-id"};
    assert(favorite_add(&value.favorites[RADIO_FM],RADIO_FM,&fm)==PERSONAL_ADDED);
    fm.khz=87550;
    assert(favorite_add(&value.favorites[RADIO_FM],RADIO_FM,&fm)==PERSONAL_ADDED);
    assert(favorite_move(&value.favorites[RADIO_FM],1,-1));
    assert(favorite_add(&value.favorites[RADIO_DAB],RADIO_DAB,&dab)==PERSONAL_ADDED);
    assert(favorite_add(&value.favorites[RADIO_WEB],RADIO_WEB,&web)==PERSONAL_ADDED);
    eq_preset_t preset={.name="Test",.curve={{{-6,1,2,3,4}},{{5}},{{6}}}};
    assert(eq_preset_add(&value.presets,&preset)==PERSONAL_ADDED);
    strcpy(preset.name,"Estremi");
    preset.curve[0]=(eq_curve_t){{-6,-6,0,6,6}};
    assert(eq_preset_add(&value.presets,&preset)==PERSONAL_ADDED);
    assert(personal_store_save(directory,PERSONAL_FAVORITES,&value));
    assert(personal_store_save(directory,PERSONAL_PRESETS,&value));
    /* Reopen the legacy formats, then confirm that the new records survive
       a write made through the old preferences contract. */
    assert(radio_preferences_load(directory,&legacy));
    assert(legacy.eq.route==3 && legacy.eq.curve[EQ_WIRED].db[0]==-5);
    legacy.volume=41;
    assert(radio_preferences_save_main(directory,&legacy));
    assert(personal_store_load(directory,PERSONAL_FAVORITES,&loaded)==PERSIST_READ_VALID);
    assert(loaded.favorites[RADIO_FM].entries[0].khz==87550);
    assert(loaded.favorites[RADIO_DAB].entries[0].dab[0]==92);
    assert(!strcmp(loaded.favorites[RADIO_WEB].entries[0].web,"stable-id"));
    assert(personal_store_load(directory,PERSONAL_PRESETS,&loaded)==PERSIST_READ_VALID);
    assert(!memcmp(loaded.presets.entries[1].curve,preset.curve,sizeof(preset.curve)));

    unsigned char raw[1+EQ_PRESETS_MAX*(EQ_PRESET_NAME_SIZE+EQ_OUTPUT_COUNT*EQ_BANDS)];
    assert(persist_record_read(directory,"eq-presets.v1",raw,sizeof(raw))==PERSIST_READ_VALID);
    unsigned char *band=raw+1+2*EQ_PRESET_NAME_SIZE+EQ_OUTPUT_COUNT*EQ_BANDS;
    memcpy(band,(unsigned char[]){254,255,6,13,14},5);
    assert(persist_record_write(directory,"eq-presets.v1",raw,sizeof(raw),true));
    assert(personal_store_load(directory,PERSONAL_PRESETS,&loaded)==PERSIST_READ_VALID);
    assert(!memcmp(&loaded.presets,&value.presets,sizeof(value.presets)));
    assert(personal_store_save(directory,PERSONAL_PRESETS,&loaded));
    assert(persist_record_read(directory,"eq-presets.v1",raw,sizeof(raw))==PERSIST_READ_VALID);
    assert(!memcmp(band,(unsigned char[]){0,0,6,12,12},5));

    char file[128];
    snprintf(file,sizeof(file),"%s/eq-presets.v1",directory);
    int fd=open(file,O_WRONLY);
    assert(fd>=0 && write(fd,"R4G27V2\0",8)==8 && !close(fd));
    assert(personal_store_load(directory,PERSONAL_PRESETS,&loaded)==PERSIST_READ_FUTURE);
    assert(!personal_store_save(directory,PERSONAL_PRESETS,&value));
    remove_fixture(directory);
}

int main(void)
{
    operations();
    catalog_changes();
    persistence();
    faults(0,true,1);
    faults(1,false,1);
    faults(2,false,1);
    faults(3,false,2);
    preference_faults(0,true,PERSIST_RECORD_ABORTED,33);
    preference_faults(1,false,PERSIST_RECORD_ABORTED,33);
    preference_faults(2,false,PERSIST_RECORD_UNCERTAIN,33);
    preference_faults(3,false,PERSIST_RECORD_UNCERTAIN,70);
    puts("PASS: favorite identities, preset curves, legacy compatibility, commit and recovery");
    return 0;
}
