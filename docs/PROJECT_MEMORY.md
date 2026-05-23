# CSMOS Project Memory

This file stores project decisions and context that should move with the
repository. Keep it updated when architectural direction changes.

## Current Direction

- CSMOS is the C/ASM port of SMOS.
- The project should have its own bootloader.
- GRUB should not be used for the active CSMOS boot path.
- Limine may remain as an optional compatibility/debug boot path.
- The root `README.md` is CSMOS-facing.
- Imported SMOS documentation is not currently kept in this repository.
- CSMOS-specific notes can live in `CSMOS.md`, `SPEC.md`, `TODO.md`, and docs
  under `docs/`.

## Bootloader Plan

Primary path:

- `bootloader/bios/stage1.S`: 512-byte BIOS boot sector.
- `bootloader/bios/stage2_entry.S`: protected-mode entry shim.
- `bootloader/src/main.c`: C stage 2 bootloader.
- `bootloader/bios/stage2.ld`: stage 2 linker script.
- `make bootloader`: builds bootloader pieces.
- `make bios-img`: creates `csmos-bios.img`.
- `make run-bios-img`: boots the raw image in QEMU.
- `make usb-bios DEVICE=/dev/...`: writes the raw custom boot image to USB.

Stage 1 is necessarily assembly because it starts at BIOS real-mode address
`0x7c00`. Stage 2 should contain the real loader logic in C.

Current stage 2 goal:

- Load the kernel ELF from the raw image payload.
- Copy `PT_LOAD` segments to physical addresses.
- Build a minimal Multiboot2 information structure.
- Jump to the kernel entry with `EAX = 0x36d76289` and `EBX = mbi`.

Optional path:

- `limine.conf`
- `make limine`
- `make iso`
- `make run-iso`
- `make run-uefi`
- `make usb DEVICE=/dev/...`

Limine is kept because it is useful while the custom bootloader matures.

## Documentation Rules

- Do not assume imported SMOS documentation is present locally.
- `README.md` should describe CSMOS.
- `CSMOS.md` is the short CSMOS-specific quickstart.
- `docs/PORTING.md` maps Rust SMOS files to CSMOS files.
- `docs/booting-real-hardware.md` should describe the no-GRUB real hardware
  path.
- If SMOS documentation is imported again later, record that decision here.

## Current Verification Status

Verified:

- `make check` passes for kernel C sources.
- `bootloader/src/main.c` passes 32-bit freestanding syntax check.
- `bootloader/bios/stage1.S` compiles as i386 assembly.
- `bootloader/bios/stage2_entry.S` compiles as i386 assembly.
- `make limine` fetched and built Limine successfully.

Not yet verified:

- `make bootloader` final binary output, because the current machine was
  missing `objcopy` or `llvm-objcopy`.
- `make build`, because the current machine was missing `x86_64-elf-gcc` or
  `x86_64-linux-gnu-gcc`.
- `make bios-img` and `make run-bios-img`.
- Real laptop USB boot.

## Important Constraints

- Actual kernel code is freestanding: no libc, no host runtime.
- The custom BIOS loader currently assumes a fixed raw disk layout.
- Secure Boot must be disabled for current real-hardware boot attempts.
- VGA text output exists for laptop visibility, but UEFI-only graphics machines
  may need a framebuffer driver later.
- A full internal-disk installer is not implemented yet.
