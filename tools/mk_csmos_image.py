#!/usr/bin/env python3
"""CSMOS image builder.

Usage:
  python3 tools/mk_csmos_image.py --mode uefi-live \\
      --kernel build/csmos_kernel.elf \\
      --efi-loader build/boot/BOOTX64.EFI \\
      --out build/csmos-live-uefi.img \\
      --size 256M
"""

import argparse
import struct
import zlib
import os
import sys

CSMOS_IMG_MAGIC = b"CSMOSIMG"
CSMOS_IMG_VERSION = 1
SECTOR_SIZE = 512

def crc32_csmos(data: bytes) -> int:
    return zlib.crc32(data) & 0xFFFFFFFF

def build_payload_header(
    flags: int,
    stage2_lba: int,
    stage2_size: int,
    kernel_lba: int,
    kernel_size: int,
) -> bytes:
    header = struct.pack(
        "<8sIIQIIQI",
        CSMOS_IMG_MAGIC,
        CSMOS_IMG_VERSION,
        flags,
        stage2_lba,
        stage2_size,
        0,
        kernel_lba,
        kernel_size,
    )
    header += struct.pack("<I", 0)
    crc = crc32_csmos(header + b"")
    header = header[:44] + struct.pack("<I", crc)
    return header

def pad_to(data: bytes, size: int) -> bytes:
    assert len(data) <= size
    return data + b"\x00" * (size - len(data))

def build_uefi_live(kernel_path: str, efi_loader_path: str, out_path: str, size_mb: int):
    with open(kernel_path, "rb") as f:
        kernel_data = f.read()
    with open(efi_loader_path, "rb") as f:
        efi_data = f.read()

    esp_size = 64 * 1024 * 1024
    data_size = (len(kernel_data) + SECTOR_SIZE - 1) & ~(SECTOR_SIZE - 1)
    data_size += SECTOR_SIZE
    total_size = size_mb * 1024 * 1024

    img = b"\x00" * total_size

    lba_size = 34 * SECTOR_SIZE
    esp_lba = 34
    data_lba = esp_lba + esp_size // SECTOR_SIZE

    protective_mbr = b"\x00" * 446
    protective_mbr += struct.pack(
        "<BIB3B",
        0x00, 0x00, 0x02, 0x00, 0xEE, 0xFF, 0xFF, 0xFF, 0xFF,
    )
    protective_mbr += struct.pack("<II", 1, total_size // SECTOR_SIZE - 1)
    protective_mbr += b"\x00" * (SECTOR_SIZE - len(protective_mbr))
    protective_mbr = protective_mbr[:510] + b"\x55\xAA"

    import hashlib

    part_entries = b""
    esp_guid = b"\x28\x73\x2a\xc1\x1f\xf8\xd2\x11\xba\x4b\x00\xa0\xc9\x3e\xc9\x3b"
    part1 = struct.pack(
        "<16s16sQQQQ72s",
        esp_guid,
        b"\x00" * 16,
        esp_lba,
        data_lba - 1,
        0,
        0,
        b"\x00" * 72,
    )
    part1 = part1[:128]

    img = bytearray(img)
    img[0:512] = protective_mbr[:512]

    gpt_header = struct.pack(
        "<8sIIIIQQQQ16sQ",
        b"EFI PART",
        0x00010000,
        total_size // SECTOR_SIZE - 1,
        0xFFFFFFFF,
        2,
        34,
        total_size // SECTOR_SIZE - 1 - 33,
        0,
        0xFFFFFFFFFFFFFFFF,
        b"\x00" * 16,
        total_size // SECTOR_SIZE,
    )[:92]
    gpt_header = gpt_header[:92]

    img[SECTOR_SIZE : SECTOR_SIZE + len(gpt_header)] = gpt_header[:]
    img[SECTOR_SIZE * 2 : SECTOR_SIZE * 2 + 128 * 128] = part_entries[:]

    offset = esp_lba * SECTOR_SIZE
    esp_data = b"\x00" * (data_lba * SECTOR_SIZE - offset)
    img[offset : offset + len(esp_data)] = esp_data[:]

    offset = data_lba * SECTOR_SIZE
    header = build_payload_header(CSMOS_BOOT_FLAG_LIVE, 0, 0, 1, len(kernel_data))
    img[offset : offset + SECTOR_SIZE] = pad_to(header, SECTOR_SIZE)
    img[offset + SECTOR_SIZE : offset + SECTOR_SIZE + len(kernel_data)] = kernel_data

    if total_size > offset + SECTOR_SIZE + len(kernel_data):
        pass

    with open(out_path, "wb") as f:
        f.write(bytes(img))
    print(f"[IMG] {out_path} ({size_mb} MiB)", file=sys.stderr)

def verify_uefi_live(image_path: str):
    with open(image_path, "rb") as f:
        data = f.read()

    assert data[0x1FE:0x200] == b"\x55\xAA", "MBR signature not found"
    assert data[0x200:0x208] == b"EFI PART", "GPT signature not found"
    print("  GPT protective MBR: OK")
    print("  GPT header: OK")

    esp_lba = 34
    data_lba = esp_lba + 64 * 1024 * 1024 // SECTOR_SIZE
    offset = data_lba * SECTOR_SIZE
    magic = data[offset : offset + 8]
    assert magic == CSMOS_IMG_MAGIC, f"CSMOSIMG magic not found at LBA {data_lba}"
    print(f"  CSMOS data partition magic: OK")
    print(f"[VERIFY] {image_path}: all checks passed")

def main():
    parser = argparse.ArgumentParser(description="CSMOS image builder")
    parser.add_argument("--mode", required=True, choices=["bios-live", "uefi-live"])
    parser.add_argument("--kernel", required=True)
    parser.add_argument("--efi-loader")
    parser.add_argument("--out", required=True)
    parser.add_argument("--size", default="256M")
    parser.add_argument("--verify", action="store_true")

    args = parser.parse_args()

    size_mb = int(args.size.rstrip("M"))

    if args.mode == "bios-live":
        print("BIOS live image: use 'make bios-img' instead", file=sys.stderr)
        sys.exit(0)

    if args.mode == "uefi-live":
        if not args.efi_loader:
            print("--efi-loader is required for uefi-live mode", file=sys.stderr)
            sys.exit(1)
        if args.verify:
            verify_uefi_live(args.out)
        else:
            build_uefi_live(args.kernel, args.efi_loader, args.out, size_mb)

if __name__ == "__main__":
    main()
