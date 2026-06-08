#ifndef CSMOS_IMAGE_FORMAT_H
#define CSMOS_IMAGE_FORMAT_H

#include <stddef.h>
#include <stdint.h>

#define CSMOS_IMG_MAGIC "CSMOSIMG"
#define CSMOS_IMG_VERSION 1U

#define CSMOS_BOOT_FLAG_LIVE       (1U << 0)
#define CSMOS_BOOT_FLAG_INSTALLER  (1U << 1)

#define KERNEL_LOAD_BUFFER 0x20000ULL

typedef struct PACKED {
    uint8_t  magic[8];
    uint32_t version;
    uint32_t flags;
    uint64_t stage2_lba;
    uint32_t stage2_size;
    uint32_t _pad1;
    uint64_t kernel_lba;
    uint32_t kernel_size;
    uint32_t crc32;
} CsmosImgHeader;

_Static_assert(sizeof(CsmosImgHeader) == 48, "CsmosImgHeader must be 48 bytes");
_Static_assert(offsetof(CsmosImgHeader, kernel_size) == 40, "kernel_size offset 40");
_Static_assert(offsetof(CsmosImgHeader, crc32) == 44, "crc32 offset 44");

#endif
