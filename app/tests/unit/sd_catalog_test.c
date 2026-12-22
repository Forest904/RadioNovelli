#define _GNU_SOURCE
#include "src/services/catalogs/sd_catalog.h"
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
    const char *files[]={"first/same.WAV","second/same.wav","track.Mp3","ignored.txt","film.MkV"};
    for(unsigned i=0;i<5;++i) { int fd=openat(root,files[i],O_CREAT|O_WRONLY,0600); assert(fd>=0); close(fd); }
    assert(!symlinkat("/",root,"escape")); assert(!symlinkat("track.Mp3",root,"link.mp3"));
    static sd_catalog_t s; pthread_mutex_init(&s.lock,NULL);
    atomic_init(&s.cancel,false); atomic_init(&s.quit,false);
    assert(sd_catalog_walk(&s,root,"",0)); assert(s.snapshot.count==4);
    char path[SD_PATH_SIZE]; assert(sd_catalog_item(&s,0,path,sizeof(path)));
    bool a=false,b=false;
    for(unsigned i=0;i<4;++i) { assert(sd_catalog_item(&s,i,path,sizeof(path))); a|=!strcmp(path,"first/same.WAV"); b|=!strcmp(path,"second/same.wav"); }
    assert(a && b && !sd_catalog_item(&s,4,path,sizeof(path)));
    sd_snapshot_t page_snapshot={0}; sd_item_t page[7]={0};
    pthread_mutex_lock(&s.lock);
    assert(!sd_catalog_page_try(&s,0,&page_snapshot,page,7));
    pthread_mutex_unlock(&s.lock);
    assert(sd_catalog_page_try(&s,0,&page_snapshot,page,7));
    assert(page_snapshot.count==4 && page[0].path[0] && !page[4].path[0]);
    bool video=false;
    for(unsigned i=0;i<4;++i) if(!strcmp(page[i].path,"film.MkV")) video=page[i].kind==SD_VIDEO_FILE;
    assert(video);
    char retained[SD_PATH_SIZE]; strcpy(retained,page[0].path);
    pthread_mutex_lock(&s.lock);
    strcpy(s.items[0].path,"changed.wav"); ++s.snapshot.revision;
    pthread_mutex_unlock(&s.lock);
    assert(!strcmp(page[0].path,retained));
    sd_item_t newer[7]={0}; sd_snapshot_t newer_snapshot={0};
    assert(sd_catalog_page_try(&s,0,&newer_snapshot,newer,7));
    assert(!strcmp(newer[0].path,"changed.wav"));
    assert(newer_snapshot.revision==page_snapshot.revision+1);
    atomic_store(&s.cancel,true); s.snapshot.count=0; lseek(root,0,SEEK_SET);
    assert(sd_catalog_walk(&s,root,"",0) && !s.snapshot.count);
    atomic_store(&s.cancel,false); assert(!sd_catalog_walk(&s,-1,"",0));
    s.snapshot.count=SD_MAX_FILES; lseek(root,0,SEEK_SET);
    assert(sd_catalog_walk(&s,root,"",0) && s.snapshot.truncated);
    for(unsigned i=0;i<5;++i) unlinkat(root,files[i],0);
    unlinkat(root,"escape",0); unlinkat(root,"link.mp3",0);
    unlinkat(root,"first",AT_REMOVEDIR); unlinkat(root,"second",AT_REMOVEDIR); close(root); rmdir(temp);
    puts("SD_CATALOG_PASS recursive, duplicate names, case, symlinks, cancellation, error, limit");
}
