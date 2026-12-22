#define _POSIX_C_SOURCE 200809L
#include "src/application/connectivity/browser_session.h"
#include "components/browser/client.h"
#include "src/application/runtime.h"
#include "src/services/simulation/mock_audio.h"
#include <assert.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

static atomic_uint acknowledgements;
static atomic_bool refuse_stop;
static pthread_mutex_t hold_mutex=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t hold_cond=PTHREAD_COND_INITIALIZER;
static bool hold_entered,hold_release;
void browser_client_init(browser_client_t *c) { memset(c,0,sizeof(*c)); }
bool browser_client_start(browser_client_t *c)
{
    c->active=true; c->pid=123; c->frame=malloc(8); assert(c->frame);
    memset(c->frame,0x5a,8);
    c->frame_size=8; c->frame_height=480; c->revision=1;
    strcpy(c->status,"Primo frame"); return true;
}
bool browser_client_start_youtube(browser_client_t *c)
{
    c->active=true; c->youtube_ready=true; c->revision=1;
    return true;
}
bool browser_client_send(browser_client_t *c,const char *command)
{
    if(strstr(command,"test_hold")) {
        pthread_mutex_lock(&hold_mutex);
        hold_entered=true; pthread_cond_broadcast(&hold_cond);
        while(!hold_release) pthread_cond_wait(&hold_cond,&hold_mutex);
        pthread_mutex_unlock(&hold_mutex);
    }
    if(strstr(command,"frame_ready")) {
        atomic_fetch_add(&acknowledgements,1);
        c->retired_frame=c->frame; c->frame=malloc(8); assert(c->frame);
        memset(c->frame,0xa5,8);
        c->frame_height=216; ++c->revision;
    }
    return true;
}
bool browser_client_text(browser_client_t *c,const char *command,const char *value)
{ (void)c; (void)command; (void)value; return true; }
void browser_client_poll(browser_client_t *c,uint32_t now)
{ (void)c; (void)now; }
void browser_client_stop(browser_client_t *c,uint32_t now)
{ (void)now; if(!atomic_load(&refuse_stop)) c->active=false; c->closing=false; ++c->revision; }
bool browser_client_destroy(browser_client_t *c)
{
    if(c->active) return false;
    free(c->frame); free(c->retired_frame); browser_client_init(c); return true;
}
int main(void)
{
    browser_session_t *session=browser_session_create();
    assert(session);
    assert(browser_session_open(session));
    browser_snapshot_t first=browser_session_wait_revision(session,1);
    assert(first.frame_height==480);
    assert(first.active && first.frame && first.revision==1);
    assert(!atomic_load(&acknowledgements));
    /* The consumer deliberately keeps this snapshot and withholds its ACK.
     * The producer cannot replace or reclaim those bytes, regardless of how
     * often a fast UI asks for another snapshot. No elapsed-time delay. */
    for(unsigned i=0;i<100;++i) {
        browser_snapshot_t held=browser_session_snapshot(session,i);
        assert(held.frame==first.frame && held.revision==first.revision);
        assert(held.frame[0]==0x5a && !atomic_load(&acknowledgements));
    }
    assert(browser_session_frame_presented(session));
    browser_snapshot_t second=browser_session_wait_revision(session,2);
    assert(second.frame_height==216);
    assert(second.frame!=first.frame && second.revision==2);
    assert(first.frame[0]==0x5a && second.frame[0]==0xa5);
    assert(second.operation.desired==APP_BROWSER);
    assert(atomic_load(&acknowledgements)==1);
    browser_session_frame_retired(session);
    assert(browser_session_command(session,"{\"command\":\"test_hold\"}\n"));
    pthread_mutex_lock(&hold_mutex);
    while(!hold_entered) pthread_cond_wait(&hold_cond,&hold_mutex);
    pthread_mutex_unlock(&hold_mutex);
    browser_snapshot_t retained=browser_session_snapshot(session,100);
    for(unsigned i=0;i<APP_COMMAND_CAPACITY;++i)
        assert(browser_session_command(session,"{\"command\":\"previous\"}\n"));
    assert(!browser_session_command(session,"{\"command\":\"reload\"}\n"));
    assert(retained.frame[0]==0xa5);
    assert(browser_session_snapshot(session,101).operation.command_high_water==APP_COMMAND_CAPACITY);
    browser_session_stop(session,100);
    assert(browser_session_snapshot(session,100).operation.stopping);
    pthread_mutex_lock(&hold_mutex);
    hold_release=true; pthread_cond_broadcast(&hold_cond);
    pthread_mutex_unlock(&hold_mutex);
    browser_snapshot_t stopped=browser_session_wait_revision(session,3);
    assert(!stopped.active);
    assert(!browser_session_snapshot(session,1100).operation.stopping);
    assert(browser_session_snapshot(session,1100).operation.observed==APP_IDLE);
    assert(browser_session_destroy(session));
    session=browser_session_create();
    assert(session && browser_session_open_youtube(session));
    browser_snapshot_t warm=browser_session_wait_revision(session,1);
    assert(warm.active && warm.youtube_ready && !warm.frame);
    assert(browser_session_destroy(session));
    resource_arbiter_t resources; resources_init(&resources);
    mock_audio_t audio={0}; player_t player;
    player_init(&player,mock_audio_port(&audio));
    player_bind_resources(&player,&resources);
    controls_t controls; controls_init(&controls);
    app_runtime_t runtime; app_runtime_init(&runtime,&player,&controls,&resources);
    assert(!app_runtime_browser_wait_failed(true,false,false,false,false,14999,0));
    assert(app_runtime_browser_wait_failed(true,false,false,false,false,15000,0));
    assert(!app_runtime_browser_wait_failed(true,true,false,false,false,15000,0));
    assert(app_runtime_browser_create(&runtime));
    assert(runtime.browser);
    assert(!app_runtime_browser_create(&runtime));
    app_browser_decision_t decision=app_runtime_browser_audio_step(&runtime,
        true,false,false,false,false,false,10);
    assert(!decision.audio_requested && !audio.starts);
    decision=app_runtime_browser_audio_step(&runtime,true,true,false,false,false,false,11);
    assert(decision.audio_requested && audio.starts==1);
    app_runtime_step(&runtime,261);
    decision=app_runtime_browser_audio_step(&runtime,true,true,false,false,true,false,262);
    assert(decision.audio_ready && player.status==PLAYER_PLAYING);
    (void)app_runtime_browser_audio_step(&runtime,true,true,true,false,false,false,263);
    assert(player.status==PLAYER_STOPPING || player.status==PLAYER_STOPPED);
    assert(!app_runtime_play(&runtime,RADIO_FM,0,264,(app_play_guard_t){0}));
    app_runtime_browser_audio_reset(&runtime);
    assert(!runtime.browser_audio_requested);
    assert(app_runtime_browser_destroy(&runtime));
    assert(!runtime.browser);
    /* An exited session worker does not prove that its child cleaned up.
     * Keep the session reachable for a later observation rather than leave
     * app_runtime with a dangling pointer. */
    atomic_store(&refuse_stop,true);
    assert(app_runtime_browser_create(&runtime));
    assert(browser_session_open(runtime.browser));
    (void)browser_session_wait_revision(runtime.browser,1);
    browser_session_t *uncertain=runtime.browser;
    assert(!app_runtime_browser_destroy(&runtime));
    assert(runtime.browser==uncertain);
    assert(!app_runtime_browser_destroy(&runtime));
    assert(runtime.browser==uncertain);
    return 0;
}
