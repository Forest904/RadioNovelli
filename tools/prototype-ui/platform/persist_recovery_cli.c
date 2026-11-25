#include "platform/persist_recovery.h"
#include <stdio.h>
#include <string.h>

int main(int argc,char **argv)
{
    static const char *names[]={"preferences","wifi","fm-cache","dab-cache",
        "camera-temp","camera-delete","mic-wav","mic-hash","mic-report",
        "preferences-backup","fm-cache-backup","dab-cache-backup","equalizer","equalizer-backup"};
    if(argc!=4 || strcmp(argv[1],"discard")) {
        fprintf(stderr,"Usage: radio4g-recover discard KIND EXACT-TEMP-NAME\n");
        return 2;
    }
    for(unsigned i=0;i<sizeof(names)/sizeof(names[0]);++i)
        if(!strcmp(argv[2],names[i])) {
            if(persist_recovery_discard((persist_residue_t)i,argv[3])) {
                printf("RECOVERY_DISCARDED kind=%s name=%s\n",names[i],argv[3]);
                return 0;
            }
            fprintf(stderr,"RECOVERY_UNCONFIRMED kind=%s name=%s\n",names[i],argv[3]);
            return 1;
        }
    fprintf(stderr,"Unknown residue kind\n");
    return 2;
}
