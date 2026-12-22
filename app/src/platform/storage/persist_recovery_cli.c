#define _GNU_SOURCE
#include "src/platform/storage/persist_recovery.h"
#include <unistd.h>
#include <sys/stat.h>
#include <stdio.h>
#include <string.h>

int main(int argc,char **argv)
{
    /* The manager keeps the directory open across the entire transaction
     * so syncfs reports writeback errors since the preceding barrier. */
    if(argc==2 && !strcmp(argv[1],"sync-app")) {
        struct stat fd,path;
        if(fstat(7,&fd) || stat("/persist",&path) || !S_ISDIR(fd.st_mode) ||
           fd.st_dev!=path.st_dev || fd.st_ino!=path.st_ino || syncfs(7)) {
            fprintf(stderr,"APP_SYNC_UNCONFIRMED\n");
            return 1;
        }
        return 0;
    }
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
