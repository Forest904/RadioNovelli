#include "src/platform/connected/connected_runner.h"
#include <assert.h>
#include <string.h>

int main(void)
{
    connected_runner_t runner={.started=true,.configured=true};
    atomic_init(&runner.closing,false);
    assert(!pthread_mutex_init(&runner.lock,NULL));
    assert(!pthread_cond_init(&runner.changed,NULL));
    assert(!pthread_cond_init(&runner.update_changed,NULL));
    runner.update_started=true;

    assert(!connected_update_request(&runner,UPDATE_CHECK,""));
    runner.online=true;
    assert(connected_update_request(&runner,UPDATE_CHECK,""));
    assert(connected_update_request(&runner,UPDATE_CHECK,""));
    update_status_t status;
    connected_update_snapshot(&runner,&status);
    assert(status.checking && !status.available[0]);

    runner.pending=false;
    runner.update.checked=true;
    strcpy(runner.release.version,"connected-12");
    strcpy(runner.release.sha256,"first");
    assert(!connected_update_request(&runner,UPDATE_INSTALL,"connected-12"));
    assert(connected_update_request(&runner,UPDATE_DOWNLOAD,"connected-12"));
    assert(runner.update_queued && runner.update_action==UPDATE_DOWNLOAD);
    assert(!connected_update_request(&runner,UPDATE_DOWNLOAD,"connected-12"));
    assert(!connected_update_request(&runner,UPDATE_CHECK,""));
    connected_update_snapshot(&runner,&status);
    assert(status.busy && !status.staged);

    runner.update_queued=false;
    runner.update.busy=false;
    strcpy(runner.staged_hash,"first");
    strcpy(runner.release.sha256,"second");
    connected_update_snapshot(&runner,&status);
    assert(!status.staged);
    assert(!connected_update_request(&runner,UPDATE_INSTALL,"connected-12"));

    strcpy(runner.staged_hash,"second");
    runner.update.check_failed=true;
    assert(!connected_update_request(&runner,UPDATE_INSTALL,"connected-12"));
    runner.update.check_failed=false;
    assert(connected_update_request(&runner,UPDATE_INSTALL,"connected-12"));
    assert(runner.update_queued && runner.update_action==UPDATE_INSTALL);
    assert(!pthread_cond_init(&runner.support_changed,NULL));
    atomic_init(&runner.support_cancel,false);
    runner.support_started=true;
    strcpy(runner.support_id,"01234567");
    connected_support_enable(&runner,true);
    connected_update_snapshot(&runner,&status);
    assert(status.support_available && status.support_enabled && !status.support_sent);
    assert(runner.support_generation==1);
    connected_support_enable(&runner,false);
    connected_update_snapshot(&runner,&status);
    assert(!status.support_enabled && runner.support_generation==2);
    assert(atomic_load(&runner.support_cancel));
    pthread_cond_destroy(&runner.support_changed);
    assert(!connected_update_request(&runner,UPDATE_INSTALL,"connected-12"));
    pthread_cond_destroy(&runner.update_changed);
    pthread_cond_destroy(&runner.changed);
    pthread_mutex_destroy(&runner.lock);
}
