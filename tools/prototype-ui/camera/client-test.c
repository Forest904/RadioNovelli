#define _POSIX_C_SOURCE 200809L
#include "camera/client.h"
#include <assert.h>
#include <stdio.h>
#include <time.h>
int main(void)
{
    for(unsigned i=0;i<10;i++) {
        camera_client_t *client=camera_client_start(); assert(client);
        uint64_t end=cam_now()+5000;
        while(cam_now()<end && !client->status.count) {
            camera_client_poll(client);
            const struct timespec pause={0,10000000}; nanosleep(&pause,NULL);
        }
        assert(client->status.count==3 && client->status.state==CAM_READY && client->status.safe);
        assert(camera_client_quiesce(client,false));
        camera_client_close(client);
    }
    puts("PASS: ten UI client restarts retain service and gallery without final cleanup");
    return 0;
}
