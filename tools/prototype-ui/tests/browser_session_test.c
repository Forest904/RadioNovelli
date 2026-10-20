#define _POSIX_C_SOURCE 200809L
#include "application/browser_session.h"
#include "browser/client.h"
#include <assert.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static atomic_uint acknowledgements;
void browser_client_init(browser_client_t *c) { memset(c,0,sizeof(*c)); }
bool browser_client_start(browser_client_t *c)
{
    c->active=true; c->pid=123; c->frame=malloc(8); assert(c->frame);
    c->frame_size=8; c->frame_height=480; c->revision=1;
    strcpy(c->status,"Primo frame"); return true;
}
bool browser_client_send(browser_client_t *c,const char *command)
{
    if(strstr(command,"frame_ready")) {
        atomic_fetch_add(&acknowledgements,1);
        c->retired_frame=c->frame; c->frame=malloc(8); assert(c->frame);
        c->frame_height=216; ++c->revision;
    }
    return true;
}
bool browser_client_text(browser_client_t *c,const char *command,const char *value)
{ (void)c; (void)command; (void)value; return true; }
void browser_client_poll(browser_client_t *c,uint32_t now)
{ (void)c; (void)now; }
void browser_client_stop(browser_client_t *c,uint32_t now)
{ (void)now; c->active=false; c->closing=false; ++c->revision; }
bool browser_client_destroy(browser_client_t *c)
{
    if(c->active) return false;
    free(c->frame); free(c->retired_frame); browser_client_init(c); return true;
}
static browser_snapshot_t wait_frame(browser_session_t *s,unsigned height)
{
    browser_snapshot_t snapshot={0};
    for(unsigned n=0;n<1000;n++) {
        snapshot=browser_session_snapshot(s,n);
        if(snapshot.frame_height==height) return snapshot;
        struct timespec pause={0,1000000}; nanosleep(&pause,NULL);
    }
    assert(!"frame timeout"); return snapshot;
}
int main(void)
{
    browser_session_t *session=browser_session_create();
    assert(session);
    assert(browser_session_open(session));
    browser_snapshot_t first=wait_frame(session,480);
    assert(first.active && first.frame && first.revision==1);
    assert(!atomic_load(&acknowledgements));
    assert(browser_session_frame_presented(session));
    browser_snapshot_t second=wait_frame(session,216);
    assert(second.frame!=first.frame && second.revision==2);
    assert(atomic_load(&acknowledgements)==1);
    browser_session_frame_retired(session);
    browser_session_stop(session,100);
    for(unsigned n=0;n<1000 && browser_session_snapshot(session,100+n).active;n++) {
        struct timespec pause={0,1000000}; nanosleep(&pause,NULL);
    }
    assert(!browser_session_snapshot(session,1100).active);
    assert(browser_session_destroy(session));
    return 0;
}
