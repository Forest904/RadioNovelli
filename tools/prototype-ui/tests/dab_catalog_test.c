#include "platform/dab_catalog.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int main(void)
{
    const char *path="/tmp/radio4g-dab-catalog-test.tsv";
    FILE *f=fopen(path,"w"); assert(f);
    assert(fputs("0\tRadio Roma\tMUX Roma\t206352\n"
                 "1\tRadio Due\tMUX Roma\t206352\n",f)>=0);
    assert(!fclose(f));
    dab_catalog_t catalog;
    assert(dab_catalog_load(&catalog,path));
    assert(catalog.count==2 && !strcmp(catalog.items[0].title,"Radio Roma"));
    assert(strstr(catalog.items[0].detail,"MUX Roma") &&
           strstr(catalog.items[0].detail,"206,352 MHz"));
    f=fopen(path,"w"); assert(f);
    assert(fputs("1\tStale\tMUX\t206352\n",f)>=0);
    assert(!fclose(f));
    assert(!dab_catalog_load(&catalog,path) && !catalog.count);
    assert(!unlink(path));
    puts("PASS DAB catalog parse and rejection");
    return 0;
}
