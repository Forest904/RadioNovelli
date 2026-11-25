#ifndef RADIO_PERSIST_RECOVERY_H
#define RADIO_PERSIST_RECOVERY_H
#include <stdbool.h>

typedef enum {
    RECOVER_PREFERENCES, RECOVER_WIFI, RECOVER_FM_CACHE, RECOVER_DAB_CACHE,
    RECOVER_CAMERA_TEMP, RECOVER_CAMERA_DELETE,
    RECOVER_MIC_WAV, RECOVER_MIC_HASH, RECOVER_MIC_REPORT,
    RECOVER_PREFERENCES_BACKUP, RECOVER_FM_CACHE_BACKUP, RECOVER_DAB_CACHE_BACKUP, RECOVER_EQUALIZER, RECOVER_EQUALIZER_BACKUP
} persist_residue_t;

/* Explicit discard of one identified incomplete transaction. This never
 * promotes a temporary to a final record or removes a valid final record. */
bool persist_recovery_discard(persist_residue_t kind,const char *name);

#ifdef PERSIST_RECOVERY_TEST
void persist_recovery_test_roots(const char *p10,const char *camera,const char *microphone);
#endif
#endif
