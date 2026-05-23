#ifndef SMOS_MEMORY_HEAP_H
#define SMOS_MEMORY_HEAP_H

#include <stddef.h>
#include <stdint.h>

#define HEAP_START ((uintptr_t)0x444444440000ULL)
#define HEAP_SIZE  (1024U * 1024U)

void heap_init(void);
void *heap_alloc(size_t size, size_t align);
void heap_free(void *ptr);

#endif
