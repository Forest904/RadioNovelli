#ifndef RADIO_FM_LINUX_H
#define RADIO_FM_LINUX_H
#include "src/platform/tuner/fm_board.h"
#include "src/platform/tuner/fm_mixer.h"
#include "src/platform/tuner/t4b_uart.h"
#include "src/services/radio/fm_rds.h"
#include "src/services/radio/dab_identity.h"
typedef struct {
    fm_sequence_t sequence;
    fm_board_t board;
    fm_board_step_t single,relays[2];
    output_endpoint_t endpoint;
    bool rerouting;
    output_endpoint_t (*desired_output)(int);
    bool (*output_volume)(fm_mixer_t *,output_endpoint_t,unsigned,bool);
    fm_mixer_t mixer;
    void *pcm_context;
    bool (*pcm_route)(void *,fm_mixer_t *);
    bool (*pcm_step)(void *);
    bool (*pcm_route_needed)(void *);
    bool (*pcm_close)(void *,fm_mixer_t *);
    t4b_uart_t uart;
    unsigned frequency,volume,query;
    unsigned target;
    int search_direction;
    uint32_t query_since;
    bool query_wait;
    bool volume_ready,volume_applied;
    bool muted,mixer_failed,dab_mode;
    unsigned dab_index;
    bool dab_identity_required;
    unsigned dab_identity_stage,dab_expected_total;
    uint8_t dab_expected_info[DAB_INFO_SIZE];
    char dab_expected_name[96],dab_expected_ensemble[64];
    fm_rds_t rds;
    uint32_t rds_samples;
    radio_reception_t reception, reception_next;
    uint32_t reception_due;
    unsigned reception_stage;
    uint32_t rds_due;
    uint32_t rds_trace_due;
    unsigned rds_stage,rds_before;
    uint16_t rds_pi,rds_pi_after;
    uint8_t rds_name[96],rds_text[384];
    size_t rds_name_size,rds_text_size;
    bool rds_started,rds_pending;
    void *trace;
    uint32_t trace_request;
    unsigned trace_status,trace_step;
} fm_linux_t;
/* Initializes state only. No hardware access until sequence polling. */
void fm_linux_init(fm_linux_t *fm);
bool fm_linux_start(fm_linux_t *fm,unsigned frequency_khz);
bool fm_linux_start_dab(fm_linux_t *fm,unsigned index);
bool fm_linux_search(fm_linux_t *fm,unsigned frequency_khz,int direction);
void fm_linux_stop(fm_linux_t *fm);
void fm_linux_poll(fm_linux_t *fm,uint32_t now);
#endif
