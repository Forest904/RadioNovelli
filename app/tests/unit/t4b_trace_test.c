#define _GNU_SOURCE
#include "src/platform/tuner/t4b_trace.h"
#include <assert.h>
int main(void)
{
    char dir[]="/tmp/radio4g-trace-test-XXXXXX";
    assert(mkdtemp(dir)); assert(!setenv("RADIO_DAB_TRACE_DIR",dir,1));
    t4b_trace_t *t=t4b_trace_create(); assert(t);
    unsigned char bytes[130];
    for(unsigned i=0;i<sizeof(bytes);++i) bytes[i]=(unsigned char)i;
    errno=EDOM;
    t4b_trace_record(t,"RX_READ",130,0,7,bytes,sizeof(bytes));
    assert(errno==EDOM && t->count==3);
    assert(t->events[0].length==64 && t->events[2].length==2);
    assert(!memcmp(t->events[1].data,bytes+64,64));
    assert(!memcmp(t->events[2].data,bytes+128,2));
    for(unsigned i=0;i<T4B_TRACE_CAPACITY;++i) t4b_trace_record(t,"FILL",0,0,0,NULL,0);
    assert(t->dropped && t->count==T4B_TRACE_CAPACITY-T4B_TRACE_CLEANUP_RESERVE);
    t->cleanup=true;
    t4b_trace_record(t,"TUNER_RELEASE",1,1,-1,NULL,0);
    assert(!strcmp(t->events[t->count-1].kind,"TUNER_RELEASE"));
    t4b_trace_finish(t);
    char file[256]; snprintf(file,sizeof(file),"%s/radio4g-dab-trace.log",dir);
    FILE *f=fopen(file,"r"); assert(f);
    char line[512]; bool release=false;
    assert(fgets(line,sizeof(line),f) && strstr(line,"DAB_TRACE_V2"));
    while(fgets(line,sizeof(line),f)) if(strstr(line,"kind=TUNER_RELEASE")) release=true;
    assert(release && !ferror(f)); fclose(f);
    assert(!unlink(file));
    snprintf(file,sizeof(file),"%s/radio4g-scan-trace-0.log",dir);
    assert(!unlink(file)); assert(!rmdir(dir));
    /* Missing directory: no scan dependency, no crash/leak, errno preserved. */
    t=t4b_trace_create(); assert(t); errno=EDOM; t4b_trace_finish(t); assert(errno==EDOM);
    puts("PASS trace chunks, bounded overflow, reserved cleanup, export and output failure");
    return 0;
}
