#define _GNU_SOURCE
#include "services/sd_catalog.h"
#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
int main(void)
{
    char temp[]="/tmp/radio-sd-XXXXXX"; assert(mkdtemp(temp));
    int root=open(temp,O_RDONLY|O_DIRECTORY); assert(root>=0);
    assert(!mkdirat(root,"first",0700)); assert(!mkdirat(root,"second",0700));
    const char *files[]={"first/same.WAV","second/same.wav","track.Mp3","ignored.txt"};
    for(unsigned i=0;i<4;++i) { int fd=openat(root,files[i],O_CREAT|O_WRONLY,0600); assert(fd>=0); close(fd); }
    assert(!symlinkat("/",root,"escape")); assert(!symlinkat("track.Mp3",root,"link.mp3"));
    static sd_catalog_t s; pthread_mutex_init(&s.lock,NULL);
    atomic_init(&s.cancel,false); atomic_init(&s.quit,false);
    assert(sd_catalog_walk(&s,root,"",0)); assert(s.snapshot.count==3);
    char path[SD_PATH_SIZE]; assert(sd_catalog_item(&s,0,path,sizeof(path)));
    bool a=false,b=false;
    for(unsigned i=0;i<3;++i) { assert(sd_catalog_item(&s,i,path,sizeof(path))); a|=!strcmp(path,"first/same.WAV"); b|=!strcmp(path,"second/same.wav"); }
    assert(a && b && !sd_catalog_item(&s,3,path,sizeof(path)));
    atomic_store(&s.cancel,true); s.snapshot.count=0; lseek(root,0,SEEK_SET);
    assert(sd_catalog_walk(&s,root,"",0) && !s.snapshot.count);
    atomic_store(&s.cancel,false); assert(!sd_catalog_walk(&s,-1,"",0));
    s.snapshot.count=SD_MAX_FILES; lseek(root,0,SEEK_SET);
    assert(sd_catalog_walk(&s,root,"",0) && s.snapshot.truncated);
    for(unsigned i=0;i<4;++i) unlinkat(root,files[i],0);
    unlinkat(root,"escape",0); unlinkat(root,"link.mp3",0);
    unlinkat(root,"first",AT_REMOVEDIR); unlinkat(root,"second",AT_REMOVEDIR); close(root); rmdir(temp);
    puts("SD_CATALOG_PASS recursive, duplicate names, case, symlinks, cancellation, error, limit");
}
