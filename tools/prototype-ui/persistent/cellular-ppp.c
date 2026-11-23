#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

/* Publish one complete ownership record BEFORE allowing the detached child
 * to exec pppd. If the launcher dies, pipe EOF prevents an unowned bearer.
 * /run is volatile; atomic no-replace publication is required here. */
static void checkpoint(const char *stage)
{
#ifdef PPP_TESTING
    const char *stop=getenv("PPP_TEST_STOP");
    if(stop && !strcmp(stop,stage)) raise(SIGSTOP);
#else
    (void)stage;
#endif
}
int main(int argc,char **argv)
{
    if(argc!=2 || strncmp(argv[1],"/dev/ttyACM",11) || !argv[1][11]) return 2;
    for(const char *p=argv[1]+11;*p;++p) if(*p<'0'||*p>'9') return 2;
    const char *root="/run/cellular",*program="/usr/sbin/pppd";
#ifdef PPP_TESTING
    root=getenv("PPP_TEST_ROOT"); program=getenv("PPP_TEST_PROGRAM");
    if(!root || !program) return 2;
#endif
    char owner[512],temporary[512];
    if(snprintf(owner,sizeof(owner),"%s/pppd.owner",root)>=(int)sizeof(owner) ||
       snprintf(temporary,sizeof(temporary),"%s/pppd.owner.new",root)>=(int)sizeof(temporary)) return 2;
    if(access(owner,F_OK)==0) return 1;
    int gate[2]; if(pipe2(gate,O_CLOEXEC)) return 1;
    pid_t child=fork();
    if(child<0) { close(gate[0]); close(gate[1]); return 1; }
    if(!child) {
        close(gate[1]);
        if(setsid()<0) _exit(125);
        struct pollfd p={.fd=gate[0],.events=POLLIN}; char go=0;
        int rc; do { rc=poll(&p,1,5000); } while(rc<0 && errno==EINTR);
        if(rc<=0 || read(gate[0],&go,1)!=1 || go!='G') _exit(125);
        close(gate[0]);
        /* Preserve a diagnostics-only descriptor until exec; never relay raw
         * PPP output or possible authentication data into our event log. */
        int diagnostic=fcntl(STDERR_FILENO,F_DUPFD_CLOEXEC,3);
        int silent=open("/dev/null",O_RDWR|O_CLOEXEC);
        if(silent<0 || dup2(silent,STDOUT_FILENO)<0 || dup2(silent,STDERR_FILENO)<0) _exit(125);
        if(silent>STDERR_FILENO) close(silent);
        execl(program,"pppd",argv[1],"115200","nodetach","noauth","noipdefault",
            "ipcp-accept-local","ipcp-accept-remote","noremoteip","novj","noipv6",
            "defaultroute","usepeerdns",
            "mtu","1280","mru","1280","lcp-echo-interval","10","lcp-echo-failure","3",
            "maxfail","1","connect","/usr/bin/cellular-chat.sh",(char *)NULL);
        if(diagnostic>=0) dprintf(diagnostic,"CELLULAR_PPP_EXEC result=failed errno=%d\n",errno);
        _exit(127);
    }
    close(gate[0]);
    signal(SIGPIPE,SIG_IGN);
    char path[64],statline[1024],record[96]; unsigned long long start=0;
    snprintf(path,sizeof(path),"/proc/%ld/stat",(long)child);
    FILE *f=fopen(path,"r");
    int ok=f && fgets(statline,sizeof(statline),f)!=NULL;
    if(f) fclose(f);
    if(ok) {
        char *tail=strrchr(statline,')'),*save=NULL,*token=NULL;
        ok=tail!=NULL;
        for(unsigned field=3;ok && field<=22;++field) {
            token=strtok_r(field==3?tail+1:NULL," \n",&save);
            if(!token) ok=0;
        }
        if(ok) { char *end; start=strtoull(token,&end,10); ok=*end==0; }
    }
    checkpoint("before-publish");
    int fd=-1;
    if(ok) { fd=open(temporary,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600); ok=fd>=0; }
    int n=snprintf(record,sizeof(record),"%ld %llu\n",(long)child,start);
    if(ok) ok=write(fd,record,(size_t)n)==n;
    if(fd>=0 && close(fd)) ok=0;
    checkpoint("after-write");
    if(ok) ok=link(temporary,owner)==0;
    if(ok) unlink(temporary);
    checkpoint("after-publish");
    if(ok) ok=write(gate[1],"G",1)==1;
    close(gate[1]);
    if(!ok) {
        int failure=errno;
        if(fd>=0) unlink(temporary);
        /* The child can only be waiting on the gate or already exiting. */
        kill(child,SIGTERM); while(waitpid(child,NULL,0)<0 && errno==EINTR) {}
        fprintf(stderr,"CELLULAR_PPP_START result=failed errno=%d\n",failure);
        return 1;
    }
    fprintf(stderr,"CELLULAR_PPP_START result=owned pid=%ld start=%llu\n",(long)child,start);
    return 0;
}
