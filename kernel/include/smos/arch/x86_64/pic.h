#ifndef SMOS_ARCH_X86_64_PIC_H
#define SMOS_ARCH_X86_64_PIC_H

#include <stdint.h>

void pic_remap(uint8_t master_base, uint8_t slave_base);
void pic_mask_all(void);

#endif
