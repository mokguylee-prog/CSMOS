#ifndef SMOS_DRIVERS_XHCI_H
#define SMOS_DRIVERS_XHCI_H

#include <stdbool.h>
#include <stdint.h>

bool xhci_init(void);
int  xhci_read_keyboard(void);

#endif
