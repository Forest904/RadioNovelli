#define _GNU_SOURCE
#include "browser/client.h"
#include "browser/jpeg.h"
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

extern char **environ;

void browser_client_init(browser_client_t *c)
{
    memset(c,0,sizeof(*c)); c->input=c->output=-1;
}

static void notice(browser_client_t *c,const char *text)
{
    snprintf(c->status,sizeof(c->status),"%s",text); ++c->revision;
}

static bool start(browser_client_t *c,bool youtube)
{
    if(c->active) return false;
    free(c->payload); free(c->frame); free(c->retired_frame); browser_client_init(c);
    int input[2],output[2];
    if(socketpair(AF_UNIX,SOCK_STREAM|SOCK_CLOEXEC,0,input)<0) {
        c->failed=true; notice(c,"Risorse browser non disponibili"); return false;
    }
    if(socketpair(AF_UNIX,SOCK_STREAM|SOCK_CLOEXEC,0,output)<0) {
        close(input[0]); close(input[1]); c->failed=true;
        notice(c,"Risorse browser non disponibili"); return false;
    }
    posix_spawn_file_actions_t actions;
    posix_spawnattr_t attr;
    posix_spawn_file_actions_init(&actions); posix_spawnattr_init(&attr);
    posix_spawn_file_actions_adddup2(&actions,input[1],STDIN_FILENO);
    posix_spawn_file_actions_adddup2(&actions,output[1],STDOUT_FILENO);
    /* Chromium stderr always goes to /dev/null inside cdp.py. The explicitly
     * selected diagnostic supervisor emits only fixed labels/numeric data. */
#if defined(RADIO_UI_LINUX) && !defined(RADIO_BROWSER_TESTING)
    bool diagnostics=getenv("RADIO_BROWSER_DIAGNOSTICS") &&
        !strcmp(getenv("RADIO_BROWSER_DIAGNOSTICS"),"1");
    if(!diagnostics)
#else
#if !defined(RADIO_UI_LINUX) || defined(RADIO_BROWSER_TESTING)
    if(!getenv("RADIO_BROWSER_TEST_DIAGNOSTICS"))
#endif
#endif
        posix_spawn_file_actions_addopen(&actions,STDERR_FILENO,"/dev/null",O_WRONLY,0);
    int fds[]={input[0],input[1],output[0],output[1]};
    for(unsigned i=0;i<4;++i) posix_spawn_file_actions_addclose(&actions,fds[i]);
    posix_spawnattr_setflags(&attr,POSIX_SPAWN_SETPGROUP);
    posix_spawnattr_setpgroup(&attr,0);
#ifdef RADIO_UI_LINUX
#ifndef RADIO_BROWSER_LAUNCH_PATH
#define RADIO_BROWSER_LAUNCH_PATH "/usr/bin/radio4g-browser-launch"
#endif
    const char *program=RADIO_BROWSER_LAUNCH_PATH;
#ifndef RADIO_BROWSER_TESTING
    if(diagnostics) program="/usr/bin/radio4g-browser-launch-diag";
#endif
    char *argv[]={(char *)program,NULL};
#ifndef RADIO_BROWSER_TESTING
    program="/proc/self/exe";
    char *connected_argv[]={"radio4g-ui",youtube?"--connected-youtube":"--connected-browser",NULL};
#endif
#else
    const char *program="/usr/bin/python3";
    const char *executable=getenv("RADIO_BROWSER_EXECUTABLE");
    const char *runtime=getenv("RADIO_BROWSER_RUNTIME");
    if(!executable) executable="/nonexistent/chromium";
    if(!runtime) runtime="/tmp/radio4g-browser-sim";
    const char *youtube_page=youtube?getenv("RADIO_YOUTUBE_TEST_PAGE"):NULL;
    if(youtube && !youtube_page) youtube_page="https://radio4g.invalid/youtube/player/";
    char *argv[]={(char *)program,RADIO_BROWSER_SCRIPT_PATH,"--executable",(char *)executable,
                  "--runtime",(char *)runtime,youtube_page?"--youtube-page":NULL,(char *)youtube_page,NULL};
#endif
#if defined(RADIO_UI_LINUX) && !defined(RADIO_BROWSER_TESTING)
    (void)argv;
    int error=posix_spawn(&c->pid,program,&actions,&attr,connected_argv,environ);
#else
    (void)youtube;
    int error=posix_spawn(&c->pid,program,&actions,&attr,argv,environ);
#endif
    posix_spawnattr_destroy(&attr); posix_spawn_file_actions_destroy(&actions);
    close(input[1]); close(output[1]);
    if(error) {
        fprintf(stderr,"BROWSER_SPAWN errno=%d\n",error);
        close(input[0]); close(output[0]); c->pid=0;
        c->failed=true; notice(c,"Browser non disponibile"); return false;
    }
    c->input=input[0]; c->output=output[0];
    fcntl(c->input,F_SETFL,O_NONBLOCK); fcntl(c->output,F_SETFL,O_NONBLOCK);
    c->active=true; notice(c,"Avvio browser..."); return true;
}

bool browser_client_start(browser_client_t *c) { return start(c,false); }
bool browser_client_start_youtube(browser_client_t *c) { return start(c,true); }

bool browser_client_send(browser_client_t *c,const char *command)
{
    size_t length=strlen(command);
    if(!c->active || c->closing || length>16384) return false;
    /* Small commands fit atomically in the socket's send buffer in normal use.
     * A partial write is a protocol fault, never retried as a new command. */
    ssize_t sent=send(c->input,command,length,MSG_NOSIGNAL|MSG_DONTWAIT);
    if(sent==(ssize_t)length) return true;
    c->failed=true; notice(c,"Browser occupato: chiudi e riapri");
    shutdown(c->input,SHUT_WR); return false;
}

bool browser_client_text(browser_client_t *c,const char *command,const char *text)
{
    if(strcmp(command,"navigate") && strcmp(command,"text") && strcmp(command,"key")) return false;
    if(strlen(text)>2048) return false;
    char json[12400];
    size_t used=(size_t)snprintf(json,sizeof(json),"{\"command\":\"%s\",\"%s\":\"",command,
                               !strcmp(command,"key")?"key":"text");
    for(const unsigned char *p=(const unsigned char *)text;*p;++p) {
        if(*p=='"' || *p=='\\') { json[used++]='\\'; json[used++]=(char)*p; }
        else if(*p<32) used+=(size_t)snprintf(json+used,sizeof(json)-used,"\\u%04x",*p);
        else json[used++]=(char)*p;
    }
    memcpy(json+used,"\"}\n",4);
    return browser_client_send(c,json);
}

void browser_client_stop(browser_client_t *c,uint32_t now)
{
    if(!c->active || c->closing) return;
    shutdown(c->input,SHUT_WR);
    c->closing=true; c->close_at=now; notice(c,"Chiusura browser...");
}

static void packet(browser_client_t *c)
{
    if(c->header[0]=='F') {
        static const unsigned char magic[]={137,80,78,71,13,10,26,10};
        unsigned height=browser_jpeg_height(c->payload,c->length);
        bool jpeg=height!=0;
        if(!jpeg) height=c->length>=24?((unsigned)c->payload[20]<<24|(unsigned)c->payload[21]<<16|
            (unsigned)c->payload[22]<<8|c->payload[23]):0;
        if(!jpeg && (c->length<24 || memcmp(c->payload,magic,8) ||
           memcmp(c->payload+16,"\0\0\4\0",4) || (height!=480 && height!=216))) {
            c->failed=true; notice(c,"Frame browser non valido"); return;
        }
        if(c->retired_frame) { c->failed=true; return; }
        c->retired_frame=c->frame; c->frame=c->payload; c->frame_size=c->length;
        c->frame_attempt=c->youtube_attempt;
        c->frame_height=height; c->payload=NULL; ++c->revision;
    } else if(c->header[0]=='R' && c->length==1 && c->payload[0]=='1') {
        c->youtube_ready=true;
        ++c->revision;
    } else if(c->header[0]=='M' && c->length==5 && c->payload[0]<=YOUTUBE_PLAYER_ERROR) {
        c->youtube_state=(youtube_player_state_t)c->payload[0];
        c->youtube_attempt=(uint32_t)c->payload[1]|(uint32_t)c->payload[2]<<8|
            (uint32_t)c->payload[3]<<16|(uint32_t)c->payload[4]<<24;
        ++c->revision;
    } else if(c->header[0]=='V' && c->length==1 && (c->payload[0]=='0' || c->payload[0]=='1')) {
        c->video_active=c->payload[0]=='1';
        ++c->revision;
    } else if(c->header[0]=='S' || c->header[0]=='U') {
        size_t limit=c->header[0]=='S'?sizeof(c->status):sizeof(c->url);
        char *dest=c->header[0]=='S'?c->status:c->url;
        if(c->length>=limit || memchr(c->payload,0,c->length)) { c->failed=true; return; }
        memcpy(dest,c->payload,c->length); dest[c->length]=0; ++c->revision;
    } else c->failed=true;
}

void browser_client_poll(browser_client_t *c,uint32_t now)
{
    if(!c->active) return;
    if(c->failed && !c->closing) browser_client_stop(c,now);
    /* Bound UI work per tick; all reads are nonblocking. */
    size_t budget=65536;
    while(budget && !c->closing) {
        bool header=c->header_used<5;
        size_t want=header?5-c->header_used:c->length-c->used;
        if(want>budget) want=budget;
        unsigned char *dest=header?c->header+c->header_used:c->payload+c->used;
        ssize_t bytes=recv(c->output,dest,want,MSG_DONTWAIT);
        if(bytes<0 && (errno==EAGAIN || errno==EINTR)) break;
        if(bytes<=0) { c->failed=true; browser_client_stop(c,now); break; }
        budget-=(size_t)bytes;
        if(header) {
            c->header_used+=(size_t)bytes;
            if(c->header_used==5) {
                c->length=(size_t)c->header[1]|(size_t)c->header[2]<<8|
                          (size_t)c->header[3]<<16|(size_t)c->header[4]<<24;
                if(!c->length || c->length>BROWSER_FRAME_MAX) { c->failed=true; break; }
                c->payload=malloc(c->length);
                if(!c->payload) { c->failed=true; break; }
            }
        } else {
            c->used+=(size_t)bytes;
            if(c->used==c->length) {
                packet(c); free(c->payload); c->payload=NULL;
                c->used=c->length=c->header_used=0;
                if(c->failed || c->header[0]=='F') break;
            }
        }
    }
    if(c->closing && now-c->close_at>=6000) kill(-c->pid,SIGKILL);
    /* Keep the exited child unreaped until its process group is cleaned up:
     * otherwise its PID could be reused between waitpid and kill. */
    siginfo_t child={0};
    if(waitid(P_PID,(id_t)c->pid,&child,WEXITED|WNOHANG|WNOWAIT)<0 || child.si_pid!=c->pid) return;
    kill(-c->pid,SIGKILL);
    int status=0;
    pid_t result=waitpid(c->pid,&status,WNOHANG);
    if(result==c->pid) {
        bool expected=c->closing && !c->failed && WIFEXITED(status) && WEXITSTATUS(status)==0;
        fprintf(stderr,"BROWSER_EXIT pid=%ld exit=%d signal=%d expected=%d protocol_failed=%d\n",
            (long)c->pid,WIFEXITED(status)?WEXITSTATUS(status):-1,
            WIFSIGNALED(status)?WTERMSIG(status):0,expected,c->failed);
        close(c->input); close(c->output); c->input=c->output=-1;
        c->pid=0; c->active=false; c->closing=false;
        c->failed=!expected; notice(c,expected?"Browser chiuso":"Browser terminato: chiudi e riapri");
    }
}

bool browser_client_destroy(browser_client_t *c)
{
    if(c->active) return false;
    free(c->payload); free(c->frame); free(c->retired_frame); browser_client_init(c); return true;
}
