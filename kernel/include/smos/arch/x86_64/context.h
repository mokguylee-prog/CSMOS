#ifndef SMOS_ARCH_X86_64_CONTEXT_H
#define SMOS_ARCH_X86_64_CONTEXT_H

#include <stdint.h>

void context_switch(uint64_t *old_rsp_out, uint64_t new_rsp);
void jump_to_task(uint64_t new_rsp) __attribute__((noreturn));

#endif
