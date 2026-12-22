#define _GNU_SOURCE
#include "src/platform/connectivity/wifi_profiles.h"
#include "src/platform/storage/persistent_state.h"
#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
int main(void)
{
    char dir[]="/tmp/radio4g-wifi-v2-XXXXXX"; assert(mkdtemp(dir));
    radio_wifi_secret_t legacy={0}; wifi_profiles_t v={0},readback={0};
    assert(radio_wifi_secret_put(&legacy,"43616666c3a8","old-password"));
    assert(radio_wifi_secret_save(dir,&legacy));
    assert(wifi_profiles_load(dir,&v) && v.count==1 && v.entries[0].network.security==WIFI_WPA2);
    assert(!strcmp(v.entries[0].network.ssid,"Caff\xc3\xa8"));
    wifi_network_t n={.supported=true,.security=WIFI_SAE}; assert(wifi_decode_ssid("Modern",&n));
    assert(wifi_profiles_put(&v,&n,"short"));
    assert(wifi_profiles_save(dir,&v));
    assert(wifi_profiles_load(dir,&readback) && readback.count==2 && readback.preferred==1);
    assert(!strcmp(readback.entries[1].password,"short"));
    assert(wifi_profiles_forget(dir,&readback,"43616666c3a8"));
    assert(wifi_profiles_load(dir,&v) && v.count==1);
    assert(radio_wifi_secret_load(dir,&legacy) && !legacy.count);
    /* Rollback can write v1; v2 is still authoritative on return. */
    assert(radio_wifi_secret_put(&legacy,"4f6c64","old-password")); assert(radio_wifi_secret_save(dir,&legacy));
    assert(wifi_profiles_load(dir,&v) && v.count==1 && !strcmp(v.entries[0].network.ssid,"Modern"));
    char file[256]; snprintf(file,sizeof(file),"%s/wifi.v2",dir);
    int header=open(file,O_WRONLY); assert(header>=0);
    unsigned char zero=0; assert(pwrite(header,&zero,1,8)==1); close(header);
    assert(!wifi_profiles_load(dir,&v)); /* count/preference metadata are covered too */
    assert(!wifi_profiles_save(dir,&readback)); /* explicit recovery required */
    assert(!unlink(file)); assert(wifi_profiles_save(dir,&readback));
    int fd=open(file,O_WRONLY); assert(fd>=0); assert(write(fd,"!",1)==1); close(fd);
    assert(!wifi_profiles_load(dir,&v)); /* Never resurrect v1 on corruption. */
    assert(!wifi_profiles_save(dir,&readback));
    assert(!unlink(file)); assert(!symlink("/dev/null",file));
    assert(!wifi_profiles_load(dir,&v)); assert(!wifi_profiles_save(dir,&readback));
    assert(!unlink(file)); assert(wifi_profiles_save(dir,&readback));
    struct stat st; assert(!stat(file,&st) && (st.st_mode&0777)==0600);
    char temp[256]; snprintf(temp,sizeof(temp),"%s/.wifi.v2.%ld.tmp",dir,(long)getpid());
    fd=open(temp,O_CREAT|O_EXCL|O_WRONLY,0600); assert(fd>=0); close(fd);
    assert(!wifi_profiles_save(dir,&readback)); /* interrupted temp not overwritten */
    assert(wifi_profiles_load(dir,&v) && v.count==1);
    unlink(temp); unlink(file); snprintf(file,sizeof(file),"%s/wifi.v1",dir); unlink(file); rmdir(dir);
    puts("Wi-Fi v2: migration, UTF-8, independent policies, forget, rollback, corruption, symlinks and interrupted temp passed");
}
