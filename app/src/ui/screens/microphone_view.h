#ifndef RADIO_MICROPHONE_VIEW_H
#define RADIO_MICROPHONE_VIEW_H
#include "src/ui/view.h"
void microphone_view_render(radio_view_t *,lv_obj_t *);
bool microphone_view_blocks(const radio_view_t *);
void microphone_view_stop(radio_view_t *);
#endif
