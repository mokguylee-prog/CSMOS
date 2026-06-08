#ifndef SMOS_ARCH_X86_64_LAPIC_H
#define SMOS_ARCH_X86_64_LAPIC_H

#include <stdint.h>

void lapic_init(uint64_t lapic_phys);
void lapic_end_of_interrupt(void);
uint64_t lapic_tick_count(void);
void lapic_timer_handler(void *registers);

#endif
