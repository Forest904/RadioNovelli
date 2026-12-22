#include "src/core/system/form.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do { if(!(x)) { fprintf(stderr,"FAIL form check at line %d\n",__LINE__); exit(1); } } while(0)
int main(void)
{
    CHECK(form_validate(FORM_NAME,"Caffè del mattino")==FORM_VALID);
    CHECK(form_validate(FORM_NAME,"   ")==FORM_REQUIRED);
    CHECK(form_validate(FORM_NAME,"bad\nname")==FORM_BAD_TEXT);
    CHECK(form_validate(FORM_NAME,"\xc0\xaf")==FORM_BAD_TEXT);
    CHECK(form_validate(FORM_NAME,"\xed\xa0\x80")==FORM_BAD_TEXT);
    CHECK(form_validate(FORM_URL,"https://radio.example:8443/live?q=a%20b")==FORM_VALID);
    CHECK(form_validate(FORM_URL,"http://[::1]:8000/live")==FORM_VALID);
    const char *bad[]={"file:///tmp/a","https://","http://user:secret@host/live","http://host:99999/a","http://host:/a","http://host:0/a","http://host/a b","http://host/%xz","http://host/%","http://[broken]/","http://host\\a"};
    for(unsigned i=0;i<sizeof(bad)/sizeof(bad[0]);++i) CHECK(form_validate(FORM_URL,bad[i])==FORM_BAD_URL);
    form_t f; char saved[64]="original";
    CHECK(form_open(&f,FORM_NAME,saved)); CHECK(form_set(&f,"Changed"));
    form_cancel(&f); CHECK(strcmp(saved,"original")==0 && !f.active);
    CHECK(form_open(&f,FORM_URL,"invalid"));
    CHECK(form_commit(&f,saved,sizeof(saved))==FORM_BAD_URL && strcmp(saved,"original")==0);
    CHECK(form_set(&f,"https://radio.example/live"));
    CHECK(form_commit(&f,saved,4)==FORM_TOO_LONG && strcmp(saved,"original")==0);
    CHECK(form_commit(&f,saved,sizeof(saved))==FORM_VALID && !f.active);
    CHECK(form_open(&f,FORM_PASSWORD,"example-secret")); form_cancel(&f);
    for(size_t i=0;i<sizeof(f);++i) CHECK(((unsigned char *)&f)[i]==0);
    puts("PASS: field validation, UTF-8, URL syntax, transactional commit/cancel, draft erasure");
    return 0;
}
