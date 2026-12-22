#include "src/platform/workers/time_status.h"
#include <assert.h>
#include <pthread.h>
#include <string.h>

static const char manual_error[]="Data/ora UTC non valida. Usa AAAA-MM-GG HH:MM.";
static const char network_error[]="Ora aggiornata; attestazione HTTPS fallita.";

static void *network_error_writer(void *unused)
{
    (void)unused;
    for(unsigned i=0;i<1000;++i) time_network_finished(false);
    return NULL;
}

int main(void)
{
    time_auto_t automatic={0};
    assert(!time_auto_due(&automatic,1000,false,0));
    assert(time_auto_due(&automatic,1000,true,0));
    assert(!time_auto_due(&automatic,2000,true,1));
    assert(!time_auto_due(&automatic,60000,true,-1));
    assert(time_auto_due(&automatic,61000,true,-1));
    assert(!time_auto_due(&automatic,180999,true,-1));
    assert(time_auto_due(&automatic,181000,true,-1));
    assert(!time_auto_due(&automatic,182000,true,2));
    assert(!time_auto_due(&automatic,183000,false,0));
    assert(!time_auto_due(&automatic,184000,true,0));
    assert(time_auto_due(&automatic,182000+12ULL*3600*1000,true,0));
    long long epoch=0;
    assert(time_parse_utc("2026-10-07 12:34",&epoch));
    assert(epoch==1791376440LL);
    assert(time_parse_utc("2028-02-29 00:00",NULL));
    assert(time_parse_italy("2026-10-07 00:50",&epoch) && epoch==1791327000LL);
    assert(time_parse_italy("2026-03-29 01:59",&epoch) && epoch==1774745940LL);
    assert(time_parse_italy("2026-03-29 03:00",&epoch) && epoch==1774746000LL);
    assert(!time_parse_italy("2026-03-29 02:30",NULL));
    assert(!time_parse_italy("2026-10-25 02:30",NULL));
    const char *bad[]={"", "1970-01-01 00:00", "2027-02-29 00:00", "2026-04-31 12:00",
        "2026-13-01 00:00", "2026-10-07 24:00", "2026-10-07 12:60",
        "2026-10-07 12:34x", "2026-10-07T12:34", "2026-10-07 12:3a"};
    for(unsigned i=0;i<sizeof(bad)/sizeof(*bad);i++) assert(!time_parse_utc(bad[i],NULL));
    time_status_t status;
    assert(!time_set_manual("2026-02-30 00:00",&status));
    assert(strstr(status.error,"non valida"));
    assert(!status.trusted);
    pthread_t writer;
    assert(!pthread_create(&writer,NULL,network_error_writer,NULL));
    for(unsigned i=0;i<1000;++i) {
        assert(!time_set_manual("invalid",&status));
        assert(!strcmp(status.error,manual_error) || !strcmp(status.error,network_error));
    }
    assert(!pthread_join(writer,NULL));
    return 0;
}
