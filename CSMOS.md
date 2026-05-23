# CSMOS

CSMOS is the C/ASM port of SMOS.

Project decisions and portable context are stored in
[`docs/PROJECT_MEMORY.md`](docs/PROJECT_MEMORY.md).

The project has two boot paths:

- `bios-img`: CSMOS' own two-stage BIOS bootloader. Stage 1 is a 512-byte
  assembly boot sector; stage 2 is C and loads the kernel ELF.
- `iso`: optional Limine BIOS/UEFI Multiboot2 image. This is kept as a useful
  compatibility and debugging path.

GRUB is not used.

## Build

```sh
make install-deps
make check
make build
```

## Own Bootloader Path

The custom bootloader path creates a raw USB/HDD-style image:

```sh
make bootloader
make bios-img
make run-bios-img
make usb-bios DEVICE=/dev/diskX
```

Current design:

- Stage 1: `bootloader/bios/stage1.S`
- Stage 2 entry: `bootloader/bios/stage2_entry.S`
- Stage 2 C loader: `bootloader/src/main.c`
- Stage 2 linker script: `bootloader/bios/stage2.ld`

Stage 1 loads a fixed raw payload from disk to low memory, switches to 32-bit
protected mode, then jumps to the C stage 2 loader. Stage 2 parses the kernel
ELF, copies loadable segments to their physical addresses, builds a minimal
Multiboot2 information structure, and jumps to the kernel entry with the
Multiboot2 boot magic.

## Limine Path

```sh
make run
make iso
make run-iso
make run-uefi
```

## USB

```sh
diskutil list                  # macOS
lsblk -d -o NAME,SIZE,MODEL    # Linux

make usb DEVICE=/dev/diskX     # macOS example
make usb DEVICE=/dev/sdX       # Linux example
```

For Limine ISO USB writing:

```sh
make usb DEVICE=/dev/diskX
```

The USB targets ask for `yes` before writing and erase the selected whole
device.
