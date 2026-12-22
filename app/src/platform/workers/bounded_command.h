#ifndef RADIO_BOUNDED_COMMAND_H
#define RADIO_BOUNDED_COMMAND_H
/* Separate CLI process used by the service helper; never called by LVGL. */
int bounded_command(unsigned seconds,char *const argv[]);
/* Preserve child output and require a positive CLI result marker. */
int bounded_command_expect(unsigned seconds,char *const argv[],const char *marker);
#endif
