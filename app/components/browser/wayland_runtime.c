#define _GNU_SOURCE
#include "wayland_runtime.h"
#include <errno.h>
#include <fcntl.h>
#include <openssl/evp.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef VIDEO_RUNTIME_PATH
#define VIDEO_RUNTIME_PATH "/run/radio4g-youtube.squashfs"
#endif
int youtube_runtime_open(void)
{
    int fd=open(VIDEO_RUNTIME_PATH,O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
    if(fd<0) return -1;
    struct stat st;
    EVP_MD_CTX *ctx=EVP_MD_CTX_new();
    bool ok=ctx && !fstat(fd,&st) && S_ISREG(st.st_mode) && st.st_uid==0 &&
        !(st.st_mode&022) && st.st_nlink==1 && st.st_size==VIDEO_RUNTIME_BYTES &&
        EVP_DigestInit_ex(ctx,EVP_sha256(),NULL)==1;
    unsigned char buf[32768],digest[32];
    off_t pos=0;
    while(ok && pos<st.st_size) {
        ssize_t n=pread(fd,buf,sizeof(buf),pos);
        if(n<0 && errno==EINTR) continue;
        ok=n>0 && EVP_DigestUpdate(ctx,buf,(size_t)n)==1;
        if(ok) pos+=n;
    }
    ok=ok && pos==st.st_size && EVP_DigestFinal_ex(ctx,digest,NULL)==1;
    EVP_MD_CTX_free(ctx);
    if(ok) {
        char hex[65];
        for(unsigned i=0;i<32;i++) snprintf(hex+2*i,3,"%02x",digest[i]);
        if(!strcmp(hex,VIDEO_RUNTIME_SHA256)) return fd;
    }
    close(fd);
    return -1;
}
