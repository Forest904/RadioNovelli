#define _GNU_SOURCE
#include "wayland_runtime.h"
#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

int main(void)
{
    char dir[]="/tmp/radio-image-XXXXXX";
    assert(mkdtemp(dir) && chdir(dir)==0);
    assert(youtube_runtime_open()==-1);
    assert(mkfifo("image",0600)==0);
    assert(youtube_runtime_open()==-1);
    assert(unlink("image")==0);
    int file=open("image",O_CREAT|O_EXCL|O_WRONLY,0644);
    assert(file>=0 && write(file,"ab",2)==2);
    assert(youtube_runtime_open()==-1);
    assert(write(file,"x",1)==1);
    assert(youtube_runtime_open()==-1);
    assert(pwrite(file,"c",1,2)==1 && close(file)==0);
    assert(chmod("image",0664)==0 && youtube_runtime_open()==-1);
    assert(chmod("image",0644)==0);
    assert(chown("image",490,490)==0 && youtube_runtime_open()==-1);
    assert(chown("image",0,0)==0);
    assert(link("image","copy")==0 && youtube_runtime_open()==-1);
    assert(unlink("copy")==0);
    int verified=youtube_runtime_open();
    assert(verified>=0 && (fcntl(verified,F_GETFD)&FD_CLOEXEC));
    assert(rename("image","original")==0 && symlink("original","image")==0);
    assert(youtube_runtime_open()==-1);
    char data[3];
    assert(read(verified,data,3)==3 && !memcmp(data,"abc",3));
    assert(close(verified)==0 && unlink("image")==0 && unlink("original")==0);
    assert(chdir("/")==0 && rmdir(dir)==0);
    return 0;
}
