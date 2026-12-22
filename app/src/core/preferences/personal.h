#ifndef RADIO_PERSONAL_H
#define RADIO_PERSONAL_H
#include "src/core/audio/equalizer.h"
#include "src/core/player/player.h"

enum { FAVORITES_MAX=32, FAVORITE_ID_SIZE=81, FAVORITE_LABEL_SIZE=257,
       DAB_FINGERPRINT_SIZE=32, EQ_PRESETS_MAX=12, EQ_PRESET_NAME_SIZE=65 };

typedef struct {
    unsigned khz;
    uint8_t dab[DAB_FINGERPRINT_SIZE];
    char web[FAVORITE_ID_SIZE];
    char label[FAVORITE_LABEL_SIZE];
} favorite_t;

typedef struct {
    favorite_t entries[FAVORITES_MAX];
    unsigned count;
} favorite_list_t;

typedef struct {
    char name[EQ_PRESET_NAME_SIZE];
    eq_curve_t curve[EQ_OUTPUT_COUNT];
} eq_preset_t;

typedef struct {
    eq_preset_t entries[EQ_PRESETS_MAX];
    unsigned count;
} eq_preset_list_t;

typedef enum { PERSONAL_FAVORITES, PERSONAL_PRESETS, PERSONAL_RECORD_COUNT } personal_record_t;
typedef enum { PERSONAL_IDLE, PERSONAL_PENDING, PERSONAL_SAVED, PERSONAL_FAILED,
               PERSONAL_READONLY } personal_status_t;
typedef enum { PERSONAL_ADDED, PERSONAL_DUPLICATE, PERSONAL_FULL, PERSONAL_INVALID } personal_add_t;

typedef struct {
    favorite_list_t favorites[RADIO_WEB+1];
    eq_preset_list_t presets;
    personal_status_t status[PERSONAL_RECORD_COUNT];
    bool busy;
} personal_t;

bool favorite_valid(radio_source_t source,const favorite_t *entry);
personal_add_t favorite_add(favorite_list_t *list,radio_source_t source,const favorite_t *entry);
bool favorite_move(favorite_list_t *list,unsigned index,int direction);
bool favorite_remove(favorite_list_t *list,unsigned index);
bool eq_preset_valid(const eq_preset_t *preset);
personal_add_t eq_preset_add(eq_preset_list_t *list,const eq_preset_t *preset);
bool eq_preset_remove(eq_preset_list_t *list,unsigned index);
void eq_preset_apply(eq_preferences_t *preferences,const eq_preset_t *preset);
#endif
