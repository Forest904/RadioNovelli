#define _GNU_SOURCE
#include "src/platform/storage/record.h"
#include "src/platform/storage/persist_file.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
static uint32_t checksum(const unsigned char *bytes,size_t size)
{
    uint32_t value=2166136261u;
    for(size_t i=0;i<size;++i) { value^=bytes[i]; value*=16777619u; }
    return value;
}
static bool directory_ok(const char *directory,bool create)
{
    struct stat st;
    if(create && mkdir(directory,0700) && errno!=EEXIST) return false;
    return !lstat(directory,&st) && S_ISDIR(st.st_mode) && st.st_uid==geteuid() &&
        !(st.st_mode&077);
}
persist_read_status_t persist_record_read(const char *directory,const char *name,unsigned char *body,size_t size)
{
    if(!directory_ok(directory,false)) {
        struct stat check;
        return lstat(directory,&check) && errno==ENOENT?PERSIST_READ_MISSING:PERSIST_READ_IO;
    }
    int dir=open(directory,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    if(dir<0) return PERSIST_READ_IO;
    int fd=openat(dir,name,O_RDONLY|O_NONBLOCK|O_NOFOLLOW|O_CLOEXEC);
    int open_error=errno;
    if(fd<0) { close(dir); return open_error==ENOENT?PERSIST_READ_MISSING:PERSIST_READ_IO; }
    struct stat st; unsigned char header[16],extra;
    persist_read_status_t result=PERSIST_READ_CORRUPT;
    if(fstat(fd,&st)) result=PERSIST_READ_IO;
    else if(!S_ISREG(st.st_mode) || st.st_uid!=geteuid() || (st.st_mode&077)) result=PERSIST_READ_FOREIGN;
    else if(st.st_size>=8 && persist_read_all(fd,header,8)) {
        if(memcmp(header,"R4G27V1\0",8))
            result=!memcmp(header,"R4G27V",6)?PERSIST_READ_FUTURE:PERSIST_READ_CORRUPT;
        else if(st.st_size==(off_t)(sizeof(header)+size) &&
                persist_read_all(fd,header+8,8) && get32(header+8)==size &&
                persist_read_all(fd,body,size) && read(fd,&extra,1)==0 &&
                get32(header+12)==checksum(body,size)) result=PERSIST_READ_VALID;
    }
    close(fd);
    close(dir); return result;
}
persist_record_result_t storage_write_record(const char *directory,const char *name,const unsigned char *body,size_t size,bool backup_old)
{
    if(!directory_ok(directory,true)) return PERSIST_RECORD_ABORTED;
    int dir=open(directory,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    if(dir<0) return PERSIST_RECORD_ABORTED;
    struct stat old;
    bool existed=fstatat(dir,name,&old,AT_SYMLINK_NOFOLLOW)==0;
    if(existed) {
        unsigned char *previous=malloc(size);
        bool valid=previous && old.st_size==(off_t)(16+size) &&
            persist_record_read(directory,name,previous,size)==PERSIST_READ_VALID;
        free(previous);
        if(!valid) { close(dir); return PERSIST_RECORD_ABORTED; }
    }
    char temp[48]; snprintf(temp,sizeof(temp),".%s.%ld.tmp",name,(long)getpid());
    int fd=openat(dir,temp,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);
    unsigned char header[16]={0}; memcpy(header,"R4G27V1\0",8);
    put32(header+8,(uint32_t)size); put32(header+12,checksum(body,size));
    bool good=fd>=0 && fchmod(fd,0600)==0 &&
        persist_write_all(fd,header,sizeof(header)) &&
        persist_write_all(fd,body,size) && fsync(fd)==0;
    if(fd>=0 && close(fd)) good=false;
    bool uncertain=false;
    if(good && existed && backup_old) {
        char backup[48],backup_temp[48];
        snprintf(backup,sizeof(backup),"%s.previous",name);
        snprintf(backup_temp,sizeof(backup_temp),".%s.previous.tmp",name);
        unlinkat(dir,backup_temp,0);
        bool backed_up=linkat(dir,name,dir,backup_temp,0)==0 &&
            renameat(dir,backup_temp,dir,backup)==0;
        good=backed_up && fsync(dir)==0;
        uncertain=backed_up && !good;
        if(!good) unlinkat(dir,backup_temp,0);
    }
    if(good) {
        bool published=renameat(dir,temp,dir,name)==0;
        good=published && fsync(dir)==0;
        uncertain=published && !good;
    }
    /* An incomplete write or uncertain publish is evidence for explicit
     * recovery. A later writer cannot silently reuse this transaction name. */
    close(dir);
    return good?PERSIST_RECORD_SAVED:uncertain?PERSIST_RECORD_UNCERTAIN:PERSIST_RECORD_ABORTED;
}

bool persist_record_write(const char *directory,const char *name,const unsigned char *body,size_t size,bool backup_old)
{
    return storage_write_record(directory,name,body,size,backup_old)==PERSIST_RECORD_SAVED;
}
