#include "services/support_report.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>

int main(void)
{
    char event[201];
    assert(support_report_event("BROWSER_EXIT pid=51 exit=-1 signal=9 query=privata URL=https://test",event));
    assert(!strcmp(event,"BROWSER_EXIT pid=51 exit=-1 signal=9"));
    assert(support_report_event("YOUTUBE_TIMING attempt=2 stage=submit elapsed_ms=0.25",event));
    assert(!strcmp(event,"YOUTUBE_TIMING attempt=2 elapsed_ms=0.25"));
    assert(!support_report_event("unknown=secret",event));
    assert(!support_report_event("BROWSER__EXIT x=0",event));
    assert(support_report_event("WIFI_STATE errno=1.5.3 token=1234567 pid=99999999999999999",event));
    assert(!strcmp(event,"WIFI_STATE"));
    char *report=support_report_collect("0123456789abcdef0123456789abcdef");
    assert(report && strlen(report)<48*1024);
    assert(strstr(report,"\"browser_runtime\":") && strstr(report,"\"kernel\":"));
    free(report);
    return 0;
}
