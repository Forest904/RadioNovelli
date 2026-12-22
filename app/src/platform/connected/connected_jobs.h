#ifndef RADIO_CONNECTED_JOBS_H
#define RADIO_CONNECTED_JOBS_H
#include "src/platform/connected/connected_runner.h"
void connected_jobs_start(connected_runner_t *);
void connected_jobs_network_locked(connected_runner_t *,bool online);
bool connected_jobs_close(connected_runner_t *);
void connected_catalog_schedule_locked(connected_runner_t *,const connected_offer_t *);
#endif
