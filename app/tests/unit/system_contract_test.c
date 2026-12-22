#include "src/core/system/system_contract.h"
#include <assert.h>
#include <stddef.h>
int main(void)
{
    for(unsigned bits=0;bits<8;bits++)
        assert(system_capability_usable((system_capability_t){bits&1,bits&2,bits&4})==(bits==7));
    energy_sample_t s=energy_convert(ENERGY_INA_BUS_UV,2626,100,NULL);
    assert(s.value==3282500 && s.validity==SAMPLE_UNCALIBRATED);
    assert(!energy_fresh(&s,100,100));
    energy_calibration_t cal={.id=7,.sense_milliohm=50,.qualified=true};
    s=energy_convert(ENERGY_LTC_VOLTAGE_UV,65535,100,&cal);
    assert(s.value==70800000 && energy_fresh(&s,200,100));
    assert(!energy_fresh(&s,99,100) && !energy_fresh(&s,201,100));
    s=energy_convert(ENERGY_LTC_CURRENT_UA,32767,100,&cal); assert(s.value==0);
    s=energy_convert(ENERGY_LTC_CURRENT_UA,0,100,&cal); assert(s.value==-1280000);
    cal.sense_milliohm=-50;
    s=energy_convert(ENERGY_LTC_CURRENT_UA,0,100,&cal); assert(s.value==1280000);
    cal.sense_milliohm=0;
    s=energy_convert(ENERGY_LTC_CURRENT_UA,0,100,&cal); assert(s.validity==SAMPLE_UNCALIBRATED);
    /* Synthetic thresholds only; no product defaults. */
    battery_policy_t p={true,7,100,120,50,100}; battery_guard_t g={0};
    s=(energy_sample_t){.channel=ENERGY_LTC_VOLTAGE_UV,.value=90,.mono_ms=0,.validity=SAMPLE_VALID,.calibration_id=7};
    assert(!battery_shutdown_due(&g,&p,&s,0));
    assert(!battery_shutdown_due(&g,&p,&s,60) && !g.pending); /* stale resets dwell */
    s.mono_ms=100; assert(!battery_shutdown_due(&g,&p,&s,100));
    s.mono_ms=200; assert(battery_shutdown_due(&g,&p,&s,200));
    assert(!battery_shutdown_due(&g,&p,&s,201));
    g=(battery_guard_t){0}; p.enabled=false;
    assert(!battery_shutdown_due(&g,&p,&s,200));
    p.enabled=true; s.calibration_id=8;
    assert(!battery_shutdown_due(&g,&p,&s,200));
    s.calibration_id=7; s.validity=SAMPLE_IO_ERROR;
    assert(!battery_shutdown_due(&g,&p,&s,200));
    return 0;
}
