/* Target-only diagnostic: no samples, tuner commands or amplifier activation. */
#include "src/platform/linux/board_port.h"
#include <tinyalsa/asoundlib.h>
#include <stdio.h>

int main(void)
{
    unsigned value;
    if(!board_read(BOARD_AMP_POWER,&value) || value ||
       !board_read(BOARD_AMP_UNMUTE,&value) || value ||
       !board_read(BOARD_AMP_FAULT,&value) || value!=1) {
        fputs("CODEC_PROBE refused: amplifier not safe\n",stderr);
        return 1;
    }
    struct pcm_config config={
        .channels=2,.rate=48000,.period_size=1024,.period_count=2,
        .format=PCM_FORMAT_S16_LE,.start_threshold=1024,.stop_threshold=2048
    };
    struct pcm *pcm=pcm_open(0,0,PCM_OUT,&config);
    if(!pcm || !pcm_is_ready(pcm)) {
        fprintf(stderr,"CODEC_PROBE open failed: %s\n",pcm?pcm_get_error(pcm):"allocation");
        if(pcm) pcm_close(pcm);
        return 1;
    }
    /* pcm_open applies hw_params, including MAX98088_REG_51.SHDNRUN.
     * No pcm_prepare/start/write: isolate configuration from playback. */
    int result=pcm_close(pcm);
    printf("CODEC_PROBE configured=48000/S16_LE/stereo frames=0 close=%d\n",result);
    return result?1:0;
}
