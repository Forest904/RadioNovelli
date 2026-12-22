#ifndef RADIO_BROWSER_PCM_FIFO_H
#define RADIO_BROWSER_PCM_FIFO_H
#include <stdbool.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef BROWSER_PCM_DIRECTORY
#define BROWSER_PCM_DIRECTORY "/run/radio4g-browser-pcm"
#endif
#define BROWSER_PCM_FIFO BROWSER_PCM_DIRECTORY "/pcm"

typedef struct {
    bool directory_owned, fifo_owned;
} browser_pcm_path_t;

static inline bool browser_pcm_unlink(browser_pcm_path_t *path)
{
    if(path->fifo_owned) {
        if(unlink(BROWSER_PCM_FIFO)) return false;
        path->fifo_owned=false;
    }
    if(path->directory_owned) {
        if(rmdir(BROWSER_PCM_DIRECTORY)) return false;
        path->directory_owned=false;
    }
    return true;
}

static inline int browser_pcm_create(browser_pcm_path_t *path)
{
    if(mkdir(BROWSER_PCM_DIRECTORY,0700)) return -1;
    path->directory_owned=true;
    if(mkfifo(BROWSER_PCM_FIFO,0600)) return -1;
    path->fifo_owned=true;
    if(chown(BROWSER_PCM_FIFO,0,490) || chmod(BROWSER_PCM_FIFO,0620)) return -1;
    return open(BROWSER_PCM_FIFO,O_RDONLY|O_NONBLOCK|O_CLOEXEC|O_NOFOLLOW);
}

static inline int browser_pcm_open_prepared(void)
{
    int parent=open(BROWSER_PCM_DIRECTORY,O_DIRECTORY|O_RDONLY|O_NOFOLLOW|O_CLOEXEC);
    if(parent<0) return -1;
    struct stat status;
    int fd=-1;
    if(!fstat(parent,&status) && !status.st_uid && (status.st_mode&0777)==0700)
        fd=openat(parent,"pcm",O_RDONLY|O_NONBLOCK|O_CLOEXEC|O_NOFOLLOW);
    close(parent);
    if(fd<0) return -1;
    if(!fstat(fd,&status) && S_ISFIFO(status.st_mode) && !status.st_uid &&
       status.st_gid==490 && (status.st_mode&0777)==0620) return fd;
    close(fd);
    return -1;
}
#endif
