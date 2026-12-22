#define _GNU_SOURCE
#include "src/platform/connectivity/wifi_profiles.h"
#include "src/platform/storage/persistent_state.h"
#include "src/platform/storage/persist_file.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/* Fixed byte encoding, no compiler struct layout or native-endian integers. */
enum { ENTRY=65+129+4+97*3+33, STORE=16+8*ENTRY };
static void wipe(void *p,size_t n) { volatile unsigned char *b=p; while(n--) *b++=0; }
static unsigned checksum(const unsigned char *b,size_t n)
{ unsigned h=2166136261u; while(n--) { h^=*b++; h*=16777619u; } return h; }
static int dir_open(const char *path,bool create)
{
    if(create && mkdir(path,0700) && errno!=EEXIST) return -1;
    int fd=open(path,O_DIRECTORY|O_RDONLY|O_NOFOLLOW|O_CLOEXEC); struct stat st;
    if(fd>=0 && (!fstat(fd,&st) && st.st_uid==geteuid() && !(st.st_mode&077))) return fd;
    if(fd>=0) { close(fd); errno=EACCES; }
    return -1;
}
static bool valid(const wifi_profiles_t *v)
{
    if(v->count>8 || (v->count && v->preferred>=v->count)) return false;
    for(unsigned i=0;i<v->count;++i) {
        const wifi_profile_t *p=&v->entries[i];
        if(!wifi_credentials_valid(&p->network,p->password)) return false;
        for(unsigned j=0;j<i;++j) if(!strcmp(p->network.hex,v->entries[j].network.hex) &&
            p->network.security==v->entries[j].network.security && p->network.tkip==v->entries[j].network.tkip) return false;
    }
    return true;
}
static bool name_from_hex(wifi_network_t *n)
{
    char escaped[129]={0}; size_t len=strnlen(n->hex,sizeof(n->hex));
    if(!len || len>64 || len%2) return false;
    for(size_t i=0;i<len/2;++i) snprintf(escaped+4*i,5,"\\x%c%c",n->hex[2*i],n->hex[2*i+1]);
    return wifi_decode_ssid(escaped,n);
}
bool wifi_profiles_load(const char *directory,wifi_profiles_t *v)
{
    memset(v,0,sizeof(*v));
    int dir=dir_open(directory,false);
    if(dir<0) return errno==ENOENT;
    int fd=openat(dir,"wifi.v2",O_RDONLY|O_NOFOLLOW|O_CLOEXEC); int error=errno; close(dir);
    if(fd<0) {
        if(error!=ENOENT) return false;
        radio_wifi_secret_t old={0};
        char path[512]; snprintf(path,sizeof(path),"%s/wifi.v1",directory); struct stat st;
        if(lstat(path,&st)) return errno==ENOENT;
        if(!radio_wifi_secret_load(directory,&old)) return false;
        v->count=old.count; v->preferred=old.preferred;
        for(unsigned i=0;i<v->count;++i) {
            wifi_profile_t *p=&v->entries[i]; p->network.supported=true;
            snprintf(p->network.hex,sizeof(p->network.hex),"%s",old.networks[i].ssid_hex);
            snprintf(p->password,sizeof(p->password),"%s",old.networks[i].password);
            if(!name_from_hex(&p->network)) { wipe(&old,sizeof(old)); return false; }
        }
        wipe(&old,sizeof(old)); return valid(v);
    }
    unsigned char bytes[STORE]; struct stat st;
    bool ok=!fstat(fd,&st) && S_ISREG(st.st_mode) && st.st_uid==geteuid() && !(st.st_mode&077) &&
        st.st_size==STORE && persist_read_all(fd,bytes,STORE);
    close(fd);
    if(!ok) { wipe(bytes,sizeof(bytes)); return false; }
    unsigned h=checksum(bytes+8,4)^checksum(bytes+16,STORE-16),stored=0;
    for(unsigned i=0;i<4;++i) stored|=(unsigned)bytes[12+i]<<(8*i);
    ok=!memcmp(bytes,"R4GWIFI2",8) && bytes[8]<=8 && bytes[9]<8 && !bytes[10] && !bytes[11] && h==stored;
    if(ok) {
        v->count=bytes[8]; v->preferred=bytes[9];
        for(unsigned i=0;i<v->count;++i) {
            const unsigned char *b=bytes+16+i*ENTRY; wifi_profile_t *p=&v->entries[i];
#define GET(field) do { memcpy(field,b,sizeof(field)); b+=sizeof(field); } while(0)
            GET(p->network.hex); GET(p->password);
            p->network.security=*b++; unsigned flags=*b++;
            p->network.hidden=flags&1; p->network.tkip=flags&2; p->network.wep_shared=flags&4;
            p->network.wep_index=*b++; p->network.eap=*b++;
            GET(p->network.identity); GET(p->network.anonymous); GET(p->network.domain); GET(p->network.certificate);
#undef GET
            p->network.supported=true;
            if(flags>7 || !name_from_hex(&p->network)) ok=false;
        }
        ok=ok && valid(v);
    }
    wipe(bytes,sizeof(bytes)); if(!ok) wipe(v,sizeof(*v)); return ok;
}
bool wifi_profiles_save(const char *directory,const wifi_profiles_t *v)
{
    if(!valid(v)) return false;
    int dir=dir_open(directory,true); if(dir<0) return false;
    /* A caller-supplied snapshot must not replace an unknown on-disk schema. */
    wifi_profiles_t existing={0};
    if(!wifi_profiles_load(directory,&existing)) { close(dir); return false; }
    wipe(&existing,sizeof(existing));
    unsigned char bytes[STORE]={0}; memcpy(bytes,"R4GWIFI2",8); bytes[8]=v->count; bytes[9]=v->preferred;
    for(unsigned i=0;i<v->count;++i) {
        unsigned char *b=bytes+16+i*ENTRY; const wifi_profile_t *p=&v->entries[i];
#define PUT(field) do { memcpy(b,field,sizeof(field)); b+=sizeof(field); } while(0)
        PUT(p->network.hex); PUT(p->password);
        *b++=p->network.security; *b++=p->network.hidden|(p->network.tkip<<1)|(p->network.wep_shared<<2);
        *b++=p->network.wep_index; *b++=p->network.eap;
        PUT(p->network.identity); PUT(p->network.anonymous); PUT(p->network.domain); PUT(p->network.certificate);
#undef PUT
    }
    unsigned h=checksum(bytes+8,4)^checksum(bytes+16,STORE-16);
    for(unsigned i=0;i<4;++i) bytes[12+i]=h>>(8*i);
    /* Serialize callers through radio_persist_begin. Never follow a stale temp. */
    char temp[64]; snprintf(temp,sizeof(temp),".wifi.v2.%ld.tmp",(long)getpid());
    struct stat st; bool ok=fstatat(dir,"wifi.v2",&st,AT_SYMLINK_NOFOLLOW)!=0?errno==ENOENT:
        S_ISREG(st.st_mode) && st.st_uid==geteuid() && !(st.st_mode&077);
    int fd=ok?openat(dir,temp,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600):-1;
    ok=fd>=0 && persist_write_all(fd,bytes,STORE) && fsync(fd)==0;
    if(fd>=0 && close(fd)) ok=false;
    if(ok) ok=renameat(dir,temp,dir,"wifi.v2")==0 && fsync(dir)==0;
    /* Preserve incomplete transactions for explicit recovery. */
    close(dir); wipe(bytes,sizeof(bytes)); return ok;
}
bool wifi_profiles_put(wifi_profiles_t *v,const wifi_network_t *n,const char *password)
{
    if(!valid(v) || !wifi_credentials_valid(n,password)) return false;
    unsigned i=0; while(i<v->count && (strcmp(v->entries[i].network.hex,n->hex) ||
        v->entries[i].network.security!=n->security || v->entries[i].network.tkip!=n->tkip)) ++i;
    if(i==v->count) { if(i==8) return false; ++v->count; }
    wipe(&v->entries[i],sizeof(v->entries[i])); v->entries[i].network=*n;
    snprintf(v->entries[i].password,sizeof(v->entries[i].password),"%s",password); v->preferred=i;
    return true;
}
bool wifi_profiles_forget(const char *directory,wifi_profiles_t *v,const char *hex)
{
    if(!valid(v)) return false;
    char retired[8][33]={{0}}; unsigned retired_count=0;
    for(unsigned i=0;i<v->count;++i) if(!strcmp(v->entries[i].network.hex,hex) &&
        wifi_is_enterprise(&v->entries[i].network))
        snprintf(retired[retired_count++],33,"%s",v->entries[i].network.certificate);
    /* Clear rollback copy first. Interrupted operation is reported incomplete;
     * once v2 commits, neither generation can resurrect the forgotten SSID. */
    radio_wifi_secret_t old={0};
    char path[512]; snprintf(path,sizeof(path),"%s/wifi.v1",directory); struct stat st;
    if(!lstat(path,&st)) {
        if(!radio_wifi_secret_load(directory,&old)) return false;
        if(radio_wifi_secret_remove(&old,hex) && !radio_wifi_secret_save(directory,&old)) {
            wipe(&old,sizeof(old)); return false;
        }
    } else if(errno!=ENOENT) return false;
    wipe(&old,sizeof(old));
    for(unsigned i=0;i<v->count;) {
        if(strcmp(v->entries[i].network.hex,hex)) { ++i; continue; }
        memmove(&v->entries[i],&v->entries[i+1],(v->count-i-1)*sizeof(v->entries[0]));
        wipe(&v->entries[--v->count],sizeof(v->entries[0]));
    }
    v->preferred=0;
    if(!wifi_profiles_save(directory,v)) return false;
    /* Production callers hold the same persistence lock as the importer.
     * Never traverse a caller-chosen parent directory to collect keys. */
    if(!strcmp(directory,"/persist/radio4g-data/v1")) {
        int root=dir_open("/persist/radio4g-data/wifi-certificates",false);
        if(root<0) return errno==ENOENT;
        bool ok=true;
        for(unsigned i=0;i<retired_count;++i) {
            bool referenced=false;
            for(unsigned j=0;j<v->count;++j) if(!strcmp(retired[i],v->entries[j].network.certificate)) referenced=true;
            if(referenced) continue;
            int dir=openat(root,retired[i],O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
            if(dir<0) { if(errno!=ENOENT) ok=false; continue; }
            const char *files[]={"ca.pem","client.pem","key.pem"};
            for(unsigned j=0;j<3;++j) if(unlinkat(dir,files[j],0) && errno!=ENOENT) ok=false;
            if(fsync(dir)) ok=false;
            close(dir);
            if(unlinkat(root,retired[i],AT_REMOVEDIR) && errno!=ENOENT) ok=false;
        }
        if(fsync(root)) ok=false;
        close(root); return ok;
    }
    return true;
}
