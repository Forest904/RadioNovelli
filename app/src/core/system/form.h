#ifndef RADIO_FORM_H
#define RADIO_FORM_H
#include <stdbool.h>
#include <stddef.h>
typedef enum { FORM_NAME, FORM_URL, FORM_PASSWORD, FORM_DATETIME, FORM_APN, FORM_PIN } form_kind_t;
typedef enum { FORM_VALID, FORM_REQUIRED, FORM_TOO_LONG, FORM_BAD_TEXT, FORM_BAD_URL, FORM_BAD_DATETIME } form_error_t;
enum { FORM_CAPACITY=1025 };
typedef struct {
    form_kind_t kind;
    char draft[FORM_CAPACITY];
    bool active;
} form_t;
/* Byte limits; service-specific policies (e.g. WPA credentials) are separate. */
size_t form_limit(form_kind_t kind);
form_error_t form_validate(form_kind_t kind,const char *text);
const char *form_error_text(form_error_t error);
bool form_open(form_t *form,form_kind_t kind,const char *initial);
bool form_set(form_t *form,const char *text);
/* Failed validation/capacity leaves destination untouched. */
form_error_t form_commit(form_t *form,char *destination,size_t capacity);
void form_cancel(form_t *form);
#endif
