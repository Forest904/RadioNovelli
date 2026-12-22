#ifndef RADIO_STORAGE_RECORD_H
#define RADIO_STORAGE_RECORD_H
#include "src/platform/storage/persistent_state.h"

/* Internal v1 codec. Integer fields are little endian on disk. */
static inline void put32(unsigned char *p,uint32_t value)
{ for(unsigned i=0;i<4;++i) p[i]=(unsigned char)(value>>(8*i)); }
static inline uint32_t get32(const unsigned char *p)
{ return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24; }

persist_record_result_t storage_write_record(const char *directory,const char *name,
    const unsigned char *body,size_t size,bool backup_old);
#endif
