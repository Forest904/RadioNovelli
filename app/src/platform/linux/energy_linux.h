#ifndef RADIO_ENERGY_LINUX_H
#define RADIO_ENERGY_LINUX_H
#include "src/core/system/system_contract.h"
/* Explicit bus/address only. No scan, FORCE, configuration or calibration writes. */
bool energy_read_register(const char *bus,unsigned address,unsigned reg,unsigned bytes,uint16_t *value);
#endif
