#ifndef RADIO_DAB_IDENTITY_H
#define RADIO_DAB_IDENTITY_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
enum { DAB_SERVICES_MAX=64, DAB_INFO_SIZE=8 };
/* Vendor GetProgramInfo: response payload byte 1 is SCIdS, 2..5 SID,
 * 6..7 EId (big endian). Preserve byte 0 too; never infer identity from index. */
static inline bool dab_info_valid(const uint8_t *p,size_t n)
{
    return p && n==DAB_INFO_SIZE && (p[2] || p[3] || p[4] || p[5]) &&
        (p[6] || p[7]);
}
static inline bool dab_info_equal(const uint8_t *a,const uint8_t *b)
{ return dab_info_valid(a,DAB_INFO_SIZE) && dab_info_valid(b,DAB_INFO_SIZE) &&
    !memcmp(a,b,DAB_INFO_SIZE); }
#endif
