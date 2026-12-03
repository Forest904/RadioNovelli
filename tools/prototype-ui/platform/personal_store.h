#ifndef RADIO_PERSONAL_STORE_H
#define RADIO_PERSONAL_STORE_H
#include "core/personal.h"
#include "platform/persistent_state.h"

persist_read_status_t personal_store_load(const char *directory,personal_record_t kind,
                                          personal_t *value);
bool personal_store_save(const char *directory,personal_record_t kind,const personal_t *value);
#endif
