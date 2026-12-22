#define _GNU_SOURCE
#include "src/platform/storage/persistent_state.h"
#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void)
{
    char directory[]="/tmp/radio4g-u27-XXXXXX";
    assert(mkdtemp(directory));
    radio_preferences_t defaults,loaded;
    radio_preferences_default(&defaults);
    assert(radio_preferences_load_status(directory,&loaded)==PERSIST_READ_MISSING);
    assert(!radio_preferences_load(directory,&loaded));
    assert(radio_preferences_save_main(directory,&defaults));
    assert(radio_preferences_load(directory,&loaded));
    assert(!memcmp(&defaults,&loaded,sizeof(defaults)));
    radio_preferences_t changed=defaults; changed.volume=57; changed.timezone=1;
    changed.eq.curve[EQ_INTERNAL].db[2]=-6; changed.eq.curve[EQ_BLUETOOTH].db[0]=6;
    assert(eq_slider_gain(0)==-6 && eq_slider_gain(12)==6);
    for(int db=-6;db<=6;++db) assert(eq_slider_gain(eq_slider_position(db))==db);
    changed.eq.route=2;
    changed.music_tab=4; /* microSD is a valid music tab */
    assert(radio_preferences_save_main(directory,&changed));
    eq_preferences_t experimental=changed.eq;
    experimental.curve[EQ_INTERNAL].db[2]=-8;
    experimental.curve[EQ_BLUETOOTH].db[0]=7;
    assert(persist_record_write(directory,"equalizer.v1",(unsigned char *)&experimental,sizeof(experimental),false));
    assert(radio_preferences_load(directory,&loaded));
    assert(!memcmp(&loaded.eq,&changed.eq,sizeof(changed.eq)));
    assert(radio_preferences_save_eq(directory,&loaded.eq)==PERSIST_RECORD_SAVED);
    assert(radio_preferences_save_eq(directory,&loaded.eq)==PERSIST_RECORD_UNCHANGED);
    memset(&loaded,0,sizeof(loaded));
    assert(radio_preferences_load(directory,&loaded));
    assert(!memcmp(&changed,&loaded,sizeof(changed)));
    char legacy_path[256];
    snprintf(legacy_path,sizeof(legacy_path),"%s/preferences.v1",directory);
    struct stat legacy;
    assert(!stat(legacy_path,&legacy) && legacy.st_size==16+36);
    radio_preferences_t bad_curve=changed;
    bad_curve.eq.curve[EQ_WIRED].db[3]=EQ_GAIN_LIMIT_DB+1;
    assert(!radio_preferences_save_eq(directory,&bad_curve.eq));
    pid_t child=fork(); assert(child>=0);
    if(!child) {
        radio_preferences_t fresh;
        _exit(radio_preferences_load(directory,&fresh) &&
              !memcmp(&changed,&fresh,sizeof(changed))?0:1);
    }
    int status; assert(waitpid(child,&status,0)==child && WIFEXITED(status) && WEXITSTATUS(status)==0);
    radio_preferences_t invalid=changed; invalid.music_tab=5;
    assert(!radio_preferences_save_main(directory,&invalid));
    assert(radio_preferences_load(directory,&loaded));
    assert(!memcmp(&changed,&loaded,sizeof(changed)));
    char path[256]; snprintf(path,sizeof(path),"%s/preferences.v1",directory);
    int fd=open(path,O_WRONLY|O_NOFOLLOW); assert(fd>=0);
    assert(write(fd,"X",1)==1); assert(!close(fd));
    assert(radio_preferences_load(directory,&loaded));
    defaults.eq=changed.eq; /* Independent EQ generation survives legacy preferences recovery. */
    assert(!memcmp(&defaults,&loaded,sizeof(defaults))); /* prior generation */
    assert(radio_preferences_load_status(directory,&loaded)==PERSIST_READ_PREVIOUS);
    assert(!radio_preferences_save_main(directory,&changed)); /* corrupt current preserved */
    fd=open(path,O_WRONLY|O_TRUNC|O_NOFOLLOW); assert(fd>=0);
    assert(write(fd,"R4G27V2",8)==8); assert(!close(fd));
    assert(radio_preferences_load_status(directory,&loaded)==PERSIST_READ_FUTURE);
    assert(!radio_preferences_save_main(directory,&changed)); /* future data preserved */
    radio_wifi_secret_t wifi={0},restored={0};
    assert(radio_wifi_secret_put(&wifi,"546573744e6574","correcthorse"));
    assert(radio_wifi_secret_save(directory,&wifi));
    assert(radio_wifi_secret_load(directory,&restored));
    assert(restored.count==1 && restored.preferred==0);
    assert(radio_wifi_secret_remove(&restored,"546573744e6574"));
    assert(radio_wifi_secret_save(directory,&restored));
    assert(radio_wifi_secret_load(directory,&wifi) && wifi.count==0);
    snprintf(path,sizeof(path),"%s/wifi.v1",directory);
    fd=open(path,O_WRONLY|O_NOFOLLOW); assert(fd>=0);
    assert(write(fd,"X",1)==1); assert(!close(fd));
    assert(!radio_wifi_secret_load(directory,&wifi)); /* no secret resurrection */
    struct stat st; assert(!stat(path,&st) && !(st.st_mode&077));
    printf("U27 state: atomic backup, corruption, forget and private permissions passed\n");
    return 0;
}
