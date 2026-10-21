#ifndef RADIO_PLATFORM_CHILD_REAP_H
#define RADIO_PLATFORM_CHILD_REAP_H
#include <stdbool.h>
#include <stdint.h>
#include <sys/types.h>

/* A signal is only a request. Success requires waitpid or ECHILD. */
bool child_reap(pid_t *pid,bool process_group,uint32_t term_ms,uint32_t kill_ms);
#endif
