#include "src/platform/linux/board_port.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if(!(x)) { fprintf(stderr,"board failure line %d\n",__LINE__); exit(1); } } while(0)
int main(void)
{
    unsigned value=99;
    CHECK(board_observe("gpiochip4: 32 GPIOs\n gpio-27 ( |ram-amp_power   ) out lo \n",BOARD_AMP_POWER,&value) && value==0);
    CHECK(board_observe(" gpio-18 ( |ram-amp_fault ) out hi",BOARD_AMP_FAULT,&value) && value==1);
    const char *bad[]={"", "gpio (|ram-amp_power_other) out hi\n",
        "gpio (|ram-amp_power) in hi\n", "gpio (|ram-amp_power) out high\n",
        "gpio (|ram-amp_power) out lo ACTIVE LOW\n", "gpio (|ram-amp_power) out ",
        "gpio (|ram-amp_power) out lo\ngpio (|ram-amp_power) out hi\n"};
    for(unsigned i=0;i<sizeof(bad)/sizeof(bad[0]);++i) {
        value=99;
        CHECK(!board_observe(bad[i],BOARD_AMP_POWER,&value));
        CHECK(value==99);
    }
    CHECK(!board_observe(NULL,BOARD_AMP_POWER,&value));
    CHECK(!board_observe("",BOARD_CONTROL_COUNT,&value));
    CHECK(!board_request(BOARD_CONTROL_COUNT,0));
    CHECK(!board_request(BOARD_AMP_POWER,2));
    puts("PASS board readback: missing, ambiguous, malformed and unchanged output on error");
    return 0;
}
