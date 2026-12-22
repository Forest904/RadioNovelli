#ifndef RADIO_FACTORY_PRESETS_H
#define RADIO_FACTORY_PRESETS_H
#include "src/core/audio/equalizer.h"
#include <stdbool.h>
#include <string.h>

typedef enum {
    EQ_NATURAL, EQ_BASS, EQ_SPEECH, EQ_POP, EQ_ROCK, EQ_CLASSICAL,
    EQ_JAZZ, EQ_BRIGHT, EQ_NIGHT, EQ_CUSTOM
} eq_preset_id_t;

typedef struct { const char *name; eq_curve_t curve; } eq_factory_t;

static inline const eq_factory_t *eq_factory(unsigned id)
{
    static const eq_factory_t catalog[EQ_CUSTOM]={
        [EQ_NATURAL]={"Naturale",{{0,0,0,0,0}}},
        [EQ_BASS]={"Bassi profondi",{{5,3,0,0,0}}},
        [EQ_SPEECH]={"Voce e parlato",{{-4,-2,2,4,0}}},
        [EQ_POP]={"Pop",{{3,1,0,2,3}}},
        [EQ_ROCK]={"Rock",{{4,2,-2,3,4}}},
        [EQ_CLASSICAL]={"Classica",{{2,0,0,1,3}}},
        [EQ_JAZZ]={"Jazz",{{3,1,1,0,2}}},
        [EQ_BRIGHT]={"Alti brillanti",{{0,0,0,3,5}}},
        [EQ_NIGHT]={"Ascolto serale",{{-4,-2,1,0,-3}}}
    };
    return id<EQ_CUSTOM?&catalog[id]:NULL;
}

static inline eq_preset_id_t eq_identify(const eq_preferences_t *eq)
{
    for(unsigned i=0;i<EQ_CUSTOM;++i) {
        unsigned j=0;
        while(j<EQ_OUTPUT_COUNT && !memcmp(&eq->curve[j],&eq_factory(i)->curve,sizeof(eq_curve_t))) ++j;
        if(j==EQ_OUTPUT_COUNT) return (eq_preset_id_t)i;
    }
    return EQ_CUSTOM;
}
#endif
