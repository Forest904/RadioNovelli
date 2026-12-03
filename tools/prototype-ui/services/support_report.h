#ifndef RADIO_SUPPORT_REPORT_H
#define RADIO_SUPPORT_REPORT_H
#include <stdbool.h>

/* Collects only normalized events. Caller owns the returned JSON. */
char *support_report_collect(const char *request);
bool support_report_event(const char *line,char result[201]);
void support_report_remember(const char *format,...) __attribute__((format(printf,1,2)));
#endif
