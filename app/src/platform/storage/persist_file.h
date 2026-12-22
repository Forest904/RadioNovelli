#ifndef RADIO_PERSIST_FILE_H
#define RADIO_PERSIST_FILE_H
#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <fcntl.h>
#include <sys/statvfs.h>
#include <unistd.h>

/* Descriptor based helpers; callers own identity, lock, format and rollback. */
static inline bool persist_write_all(int fd,const void *buffer,size_t size)
{
    const unsigned char *p=buffer;
    while(size) {
        ssize_t n=write(fd,p,size);
        if(n<0 && errno==EINTR) continue;
        if(n<=0) return false;
        p+=(size_t)n; size-=(size_t)n;
    }
    return true;
}
static inline bool persist_read_all(int fd,void *buffer,size_t size)
{
    unsigned char *p=buffer;
    while(size) {
        ssize_t n=read(fd,p,size);
        if(n<0 && errno==EINTR) continue;
        if(n<=0) return false;
        p+=(size_t)n; size-=(size_t)n;
    }
    return true;
}
static inline bool persist_sync_directory(const char *path)
{
    int fd=open(path,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    bool good=fd>=0 && fsync(fd)==0;
    if(fd>=0 && close(fd)) good=false;
    return good;
}
static inline bool persist_has_space(const char *path,uint64_t required)
{
    struct statvfs space;
    return statvfs(path,&space)==0 && (uint64_t)space.f_bavail*space.f_frsize>=required;
}
#endif
