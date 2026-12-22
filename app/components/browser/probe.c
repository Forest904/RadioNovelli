/* RAM-only diagnostic consumer: no screenshots, URLs or page strings in logs.
 * Build with client.c, RADIO_UI_LINUX and RADIO_BROWSER_TESTING; the test
 * launcher is selected at compile time; production launch stays unchanged.
 */
#define _POSIX_C_SOURCE 200809L
#include "components/browser/client.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static uint32_t now_ms(void)
{
    struct timespec now; clock_gettime(CLOCK_MONOTONIC,&now);
    return (uint32_t)(now.tv_sec*1000u+now.tv_nsec/1000000u);
}

int main(int argc,char **argv)
{
    if(argc!=2 || (strcmp(argv[1],"light") && strcmp(argv[1],"youtube") &&
                  strcmp(argv[1],"local") && strcmp(argv[1],"pipe"))) return 2;
    bool local=!strcmp(argv[1],"local") || !strcmp(argv[1],"pipe");
    if(!strcmp(argv[1],"pipe")) setenv("RADIO_BROWSER_PROBE_MODE","pipe",1);
    browser_client_t client; browser_client_init(&client);
    if(!browser_client_start(&client)) return 1;
    uint32_t start=now_ms(),navigation=0,last_frame=0;
    unsigned frames=0,revision=0; bool requested=false,ready=false;
    while(client.active && !client.failed && now_ms()-start<210000) {
        browser_client_poll(&client,now_ms());
        if(client.revision!=revision) {
            revision=client.revision;
            const char *state="other";
            if(!strcmp(client.status,"Pronto")) { state="ready"; if(requested) ready=true; }
            else if(local && !strcmp(client.status,"Inserisci un indirizzo o una ricerca")) { state="ready"; ready=true; }
            else if(!strncmp(client.status,"Pagina non raggiungibile",24)) state="unreachable";
            else if(!strncmp(client.status,"Pagina lenta",12)) state="slow";
            else if(!strncmp(client.status,"Caricamento",11)) state="loading";
            printf("BROWSER_PROBE state=%s elapsed_ms=%u\n",state,now_ms()-start);
        }
        if(client.retired_frame) { free(client.retired_frame); client.retired_frame=NULL; }
        if(client.frame) {
            uint32_t now=now_ms();
            printf("BROWSER_PROBE frame=%u elapsed_ms=%u interval_ms=%u bytes=%zu\n",
                   ++frames,now-start,last_frame?now-last_frame:0,client.frame_size);
            last_frame=now;
            /* Discard pixels immediately: this gate excludes LVGL cost. */
            free(client.frame); client.frame=NULL;
            browser_client_send(&client,"{\"command\":\"frame_ready\"}\n");
            if(!requested && !local) {
                requested=true; navigation=now;
                browser_client_text(&client,"navigate",!strcmp(argv[1],"youtube")?
                                    "https://www.youtube.com/":"https://example.com/");
                puts("BROWSER_PROBE navigation_sent=1");
            }
            fflush(stdout);
        }
        if(requested && now_ms()-navigation>=150000) break;
        if(local && ready && now_ms()-start>=20000) break;
        struct timespec pause={0,20000000}; nanosleep(&pause,NULL);
    }
    bool failed=client.failed;
    printf("BROWSER_PROBE end elapsed_ms=%u frames=%u failed=%d active=%d\n",
           now_ms()-start,frames,client.failed,client.active);
    browser_client_stop(&client,now_ms());
    uint32_t closing=now_ms();
    while(client.active && now_ms()-closing<10000) {
        browser_client_poll(&client,now_ms());
        struct timespec pause={0,20000000}; nanosleep(&pause,NULL);
    }
    printf("BROWSER_PROBE cleanup elapsed_ms=%u active=%d failed=%d\n",
           now_ms()-closing,client.active,client.failed);
    bool okay=ready && !failed && !client.failed && !client.active;
    if(!browser_client_destroy(&client)) okay=false;
    return okay?0:1;
}
