#include "src/core/system/system_contract.h"
system_snapshot_t system_snapshot_initial(void)
{
    system_snapshot_t s={.version=SYSTEM_CONTRACT_VERSION};
    s.dim.implemented=s.standby.implemented=s.halt.implemented=s.telemetry.implemented=true;
    return s;
}
bool system_capability_usable(system_capability_t c)
{ return c.implemented && c.observed && c.qualified; }
energy_sample_t energy_convert(energy_channel_t channel,uint16_t raw,uint64_t now,const energy_calibration_t *c)
{
    energy_sample_t s={.channel=channel,.raw=raw,.mono_ms=now,.validity=SAMPLE_UNCALIBRATED};
    if(channel==ENERGY_INA_BUS_UV) s.value=(int64_t)raw*1250;
    else if(channel==ENERGY_LTC_VOLTAGE_UV) s.value=(int64_t)raw*70800000/65535;
    else if(channel==ENERGY_LTC_CURRENT_UA) {
        if(!c || c->sense_milliohm==0 || c->sense_milliohm < -100000 || c->sense_milliohm>100000) return s;
        s.value=((int64_t)raw-32767)*64000000/((int64_t)c->sense_milliohm*32767);
    } else { s.validity=SAMPLE_ABSENT; return s; }
    if(c) { s.calibration_id=c->id; if(c->id && c->qualified) s.validity=SAMPLE_VALID; }
    return s;
}
bool energy_fresh(const energy_sample_t *s,uint64_t now,uint64_t maximum_age)
{ return s && s->validity==SAMPLE_VALID && now>=s->mono_ms && now-s->mono_ms<=maximum_age; }
bool battery_shutdown_due(battery_guard_t *g,const battery_policy_t *p,const energy_sample_t *s,uint64_t now)
{
    if(g->latched) return false;
    if(!p->enabled || !p->calibration_id || p->low_uv<=0 || p->recovery_uv<=p->low_uv ||
       !p->maximum_age_ms || !p->dwell_ms || !energy_fresh(s,now,p->maximum_age_ms) ||
       s->channel!=ENERGY_LTC_VOLTAGE_UV || s->calibration_id!=p->calibration_id) {
        g->pending=false; return false;
    }
    if(s->value>=p->recovery_uv) { g->pending=false; return false; }
    if(!g->pending && s->value<=p->low_uv) { g->pending=true; g->since_ms=now; }
    if(g->pending && now<g->since_ms) { g->pending=false; return false; }
    if(g->pending && now-g->since_ms>=p->dwell_ms) { g->latched=true; return true; }
    return false;
}
