#ifndef SMOS_MEMORY_DMA_H
#define SMOS_MEMORY_DMA_H

#include <stddef.h>
#include <stdint.h>

void *dma_alloc_contiguous(size_t size, uint64_t *out_phys);
void dma_free_contiguous(void *virt, size_t size);
void *mmio_map_uncached(uint64_t phys_addr, size_t size);

#endif
