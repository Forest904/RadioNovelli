#define _GNU_SOURCE
#include "src/platform/audio/bt_output.h"
#include "src/platform/workers/child_reap.h"
#include <assert.h>
#include <errno.h>
#include <spawn.h>
#include <sys/wait.h>

static pid_t spawned=100;
static bool exited;
static unsigned attempts;

int __wrap_posix_spawn(pid_t *pid,const char *path,const posix_spawn_file_actions_t *actions,
                       const posix_spawnattr_t *attrs,char *const argv[],char *const env[])
{
    (void)path; (void)actions; (void)attrs; (void)argv; (void)env;
    *pid=++spawned;
    return 0;
}
pid_t __wrap_waitpid(pid_t pid,int *status,int flags)
{
    (void)status;
    assert(pid==spawned && flags==WNOHANG);
    if(!exited) { errno=EIO; return -1; }
    return pid;
}
bool child_reap(pid_t *pid,bool group,uint32_t term_ms,uint32_t kill_ms)
{
    assert(*pid==spawned && !group && term_ms && kill_ms);
    ++attempts;
    if(!exited) return false;
    *pid=0;
    return true;
}
int main(void)
{
    const char address[]="F0:D3:1F:3D:29:F7";
    for(unsigned n=0;n<100;n++) {
        bt_output_t first={.fd=-1}, next={.fd=-1};
        exited=false;
        assert(bt_output_open(&first,address,48000));
        pid_t original=first.pid;
        assert(!bt_output_open(&next,address,48000));
        assert(bt_output_write(&first,NULL,0,50,false)<0);
        assert(!bt_output_close(&first));
        assert(first.fd==-1 && first.pid==original);
        assert(!bt_output_close(&first) && !bt_output_idle());
        assert(!bt_output_open(&next,address,44100) && spawned==original);
        assert(bt_output_state()==AUDIO_OUTPUT_BT_ERROR);
        exited=true;
        assert(bt_output_open(&next,address,44100));
        assert(bt_output_close(&first) && !bt_output_idle());
        assert(bt_output_close(&next) && bt_output_close(&next));
        assert(bt_output_idle() && attempts==2*(n+1));
    }
}
