#ifndef RADIO_BOUNDED_COMMAND_H
#define RADIO_BOUNDED_COMMAND_H
/* Separate CLI process used by the service helper; never called by LVGL. */
int bounded_command(unsigned seconds,char *const argv[]);
#endif
