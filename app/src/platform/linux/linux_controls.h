#ifndef RADIO_LINUX_CONTROLS_H
#define RADIO_LINUX_CONTROLS_H
#include "src/core/system/input.h"
typedef struct { int fd[3]; bool failed; input_t *input; } linux_controls_t;
bool linux_controls_open(linux_controls_t *controls, input_t *input);
void linux_controls_poll(linux_controls_t *controls);
bool linux_controls_close(linux_controls_t *controls);
#endif
