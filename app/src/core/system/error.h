#ifndef RADIO_SYSTEM_ERROR_H
#define RADIO_SYSTEM_ERROR_H
#include <stdbool.h>

/* Domain codes remain available to diagnostics, even if cleanup failed. */
typedef enum {
    RADIO_OK, RADIO_INVALID, RADIO_UNAVAILABLE, RADIO_TIMEOUT, RADIO_CANCELLED,
    RADIO_IO, RADIO_PROTOCOL, RADIO_INCOMPATIBLE, RADIO_COMMIT_UNCERTAIN,
    RADIO_RELEASE_UNCERTAIN, RADIO_COMMIT_AND_RELEASE_UNCERTAIN
} radio_error_category_t;
typedef enum { RADIO_WORKER, RADIO_STORAGE, RADIO_OUTPUT, RADIO_SERVICE } radio_component_t;
typedef struct {
    radio_error_category_t category;
    radio_component_t component;
    int code, native_code;
    bool retryable;
} radio_error_t;

static inline radio_error_t radio_error(radio_component_t component,
    radio_error_category_t category,int code,int native_code)
{
    return (radio_error_t){category,component,code,native_code,
        category==RADIO_TIMEOUT || category==RADIO_UNAVAILABLE};
}
#endif
