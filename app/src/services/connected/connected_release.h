#ifndef RADIO_CONNECTED_RELEASE_H
#define RADIO_CONNECTED_RELEASE_H
#include <stdbool.h>
#include <stddef.h>
typedef struct {
    char version[80],notes[1024],sha256[65],path[80];
    size_t bytes;
} connected_release_t;
bool connected_release_verify(const unsigned char *envelope,size_t length,const unsigned char key[32],
                              const char *model,const char *installed,const char *offered,connected_release_t *out);
bool connected_bytes_match(const unsigned char *data,size_t size,const char *hex);
#endif
