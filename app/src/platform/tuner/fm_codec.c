#include "src/platform/tuner/fm_codec.h"
#include "src/platform/linux/board_port.h"
#include <tinyalsa/asoundlib.h>
#include <stdio.h>
bool fm_codec_initialize(void)
{
    unsigned value;
    if(!board_read(BOARD_AMP_POWER,&value) || value ||
       !board_read(BOARD_AMP_UNMUTE,&value) || value ||
       !board_read(BOARD_AMP_FAULT,&value) || value!=1) return false;
    /* The installed MAX98088 driver sets SHDNRUN only in hw_params.
     * Analog mixer writes alone leave a cold codec shut down. Use ALSA,
     * preserving driver/regmap ownership; no prepare/start or PCM samples. */
    struct pcm_config config={
        .channels=2,.rate=48000,.period_size=1024,.period_count=2,
        .format=PCM_FORMAT_S16_LE,.start_threshold=1024,.stop_threshold=2048
    };
    struct pcm *pcm=pcm_open(0,0,PCM_OUT,&config);
    if(!pcm || !pcm_is_ready(pcm)) {
        fprintf(stderr,"FM_CODEC_OPEN_FAILED %s\n",pcm?pcm_get_error(pcm):"allocation");
        if(pcm) pcm_close(pcm);
        return false;
    }
    int result=pcm_close(pcm);
    fprintf(stderr,"FM_CODEC_INITIALIZE rate=48000 frames=0 close=%d\n",result);
    return result==0;
}
