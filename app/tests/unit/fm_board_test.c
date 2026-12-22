#include "src/platform/tuner/fm_board.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if(!(x)) { fprintf(stderr,"FM board failure %d\n",__LINE__); exit(1); } } while(0)
static unsigned requests,level;
static bool reject,missing;
bool board_request(board_control_t c,unsigned value)
{ (void)c; (void)value; ++requests; return !reject; }
bool board_read(board_control_t c,unsigned *value)
{ (void)c; *value=level; return !missing; }
int main(void)
{
    const fm_board_step_t steps[]={{BOARD_AMP_UNMUTE,0},{BOARD_AMP_FAULT,1},{BOARD_AMP_POWER,0}};
    fm_board_t board; fm_board_begin(&board,steps,3);
    level=1;
    CHECK(fm_board_poll(&board,0)==FM_OP_PENDING && board.index==0);
    CHECK(fm_board_poll(&board,50)==FM_OP_PENDING && requests==1);
    level=0; fm_board_poll(&board,51); CHECK(board.index==1);
    level=1; fm_board_poll(&board,52); CHECK(board.index==2);
    level=0; fm_board_poll(&board,53);
    CHECK(fm_board_poll(&board,54)==FM_OP_DONE && requests==3);
    requests=0; missing=true; fm_board_begin(&board,steps,3);
    for(unsigned i=0;i<500;++i) fm_board_poll(&board,i);
    CHECK(requests==3 && fm_board_poll(&board,500)==FM_OP_FAILED);
    missing=false; reject=true; requests=0; fm_board_begin(&board,steps,3);
    for(unsigned i=0;i<4;++i) fm_board_poll(&board,i);
    CHECK(requests==3 && fm_board_poll(&board,5)==FM_OP_FAILED);
    puts("PASS FM GPIO batch: confirmation, bounded timeout, all cleanup writes attempted");
    return 0;
}
