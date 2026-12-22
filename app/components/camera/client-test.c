#define _POSIX_C_SOURCE 200809L
#include "components/camera/client.h"
#include <assert.h>
#include <stdio.h>
#include <time.h>
int main(int argc,char **argv)
{
    (void)argv;
    if(argc>1) {
        camera_client_t *client=camera_client_start(); assert(client);
        assert(camera_client_command(client,CAM_PREVIEW_START,0));
        pthread_mutex_lock(&client->mutex);
        uint32_t submitted=client->serial;
        pthread_mutex_unlock(&client->mutex);
        uint64_t end=cam_now()+2500;
        bool acknowledged=false;
        while(cam_now()<end && !acknowledged) {
            pthread_mutex_lock(&client->mutex);
            acknowledged=client->acknowledged>=submitted;
            if(acknowledged) {
                assert(client->changed);
                assert(client->pending.state==CAM_PREVIEW);
            }
            pthread_mutex_unlock(&client->mutex);
            if(!acknowledged) {
                const struct timespec pause={0,10000000}; nanosleep(&pause,NULL);
            }
        }
        assert(acknowledged);
        while(cam_now()<end && !client->preview_number) {
            camera_client_poll(client);
            const struct timespec pause={0,10000000}; nanosleep(&pause,NULL);
        }
        assert(client->status.count==26 && client->status.state==CAM_PREVIEW);
        assert(client->preview_number);
        assert(client->pixels.preview[0]==319 && client->pixels.preview[319]==0);
        assert(camera_client_quiesce(client,false));
        assert(camera_client_close(client));
        puts("PASS: populated gallery does not delay preview; preview-only mirror and stop");
        return 0;
    }
    for(unsigned i=0;i<10;i++) {
        camera_client_t *client=camera_client_start(); assert(client);
        uint64_t end=cam_now()+5000;
        while(cam_now()<end && !client->status.count) {
            camera_client_poll(client);
            const struct timespec pause={0,10000000}; nanosleep(&pause,NULL);
        }
        assert(client->status.count==3 && client->status.state==CAM_READY && client->status.safe);
        assert(camera_client_quiesce(client,false));
        assert(camera_client_close(client));
    }
    puts("PASS: ten UI client restarts retain service and gallery without final cleanup");
    return 0;
}
