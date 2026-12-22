#ifndef RADIO_FM_REQUEST_H
#define RADIO_FM_REQUEST_H
#include <stdbool.h>
/* FM-only item namespace: catalogue indices remain 0..2. Explicit requests
 * carry kHz and an optional seek direction through the serialized player. */
enum { FM_MIN_KHZ=87500, FM_MAX_KHZ=108000, FM_STEP_KHZ=50,
       FM_REQUEST_FLAG=0x100000, FM_BACKWARD_FLAG=0x200000,
       FM_FORWARD_FLAG=0x400000, FM_NEAR_FLAG=0x800000,
       FM_FREQUENCY_MASK=0x1ffff, FM_NEAR_RADIUS_KHZ=500 };
static inline bool fm_frequency_valid(unsigned khz)
{ return khz>=FM_MIN_KHZ && khz<=FM_MAX_KHZ && khz%FM_STEP_KHZ==0; }
static inline unsigned fm_request(unsigned khz,int direction)
{ return FM_REQUEST_FLAG | khz | (direction==2?FM_NEAR_FLAG:
         direction<0?FM_BACKWARD_FLAG:direction>0?FM_FORWARD_FLAG:0); }
static inline bool fm_request_decode(unsigned item,unsigned *khz,int *direction)
{
    static const unsigned presets[]={87900,87600,98700};
    if(item<sizeof(presets)/sizeof(*presets)) { *khz=presets[item]; *direction=0; return true; }
    unsigned flags=item & ~FM_FREQUENCY_MASK;
    if(flags!=FM_REQUEST_FLAG && flags!=(FM_REQUEST_FLAG|FM_BACKWARD_FLAG) &&
       flags!=(FM_REQUEST_FLAG|FM_FORWARD_FLAG) &&
       flags!=(FM_REQUEST_FLAG|FM_NEAR_FLAG)) return false;
    *khz=item & FM_FREQUENCY_MASK;
    *direction=flags&FM_NEAR_FLAG?2:flags&FM_BACKWARD_FLAG?-1:flags&FM_FORWARD_FLAG?1:0;
    return fm_frequency_valid(*khz);
}
#endif
