#ifndef SMOS_DRIVERS_PS2_KEYBOARD_H
#define SMOS_DRIVERS_PS2_KEYBOARD_H

#include <stdbool.h>

void ps2_keyboard_init(void);
void ps2_keyboard_handler(void *registers);
bool ps2_try_getc(char *out);

#endif
