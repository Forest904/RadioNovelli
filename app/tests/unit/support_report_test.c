#include "src/services/connected/support_report.h"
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
    support_report_remember("YOUTUBE_IFRAME_ERROR attempt=2 code=153 query=privata");
    for(unsigned i=0;i<80;++i) {
        support_report_remember("YOUTUBE_MEDIA attempt=2 position_ms=%u loaded_permille=667",i);
        support_report_remember("YOUTUBE_TRANSITION attempt=2 state=4 monotonic_ms=%u",i);
    }
    char *report=support_report_collect("0123456789abcdef0123456789abcdef");
    assert(report && strlen(report)<48*1024);
    assert(strstr(report,"\"browser_runtime\":") && strstr(report,"\"kernel\":"));
    assert(strstr(report,"YOUTUBE_IFRAME_ERROR attempt=2 code=153"));
    assert(strstr(report,"YOUTUBE_MEDIA attempt=2 position_ms=79 loaded_permille=667"));
    assert(!strstr(report,"query=privata"));
    free(report);
    return 0;
}
