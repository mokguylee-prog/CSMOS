# CSMOS Specification

## Goal

x86-64 bare-metal RTOS kernel in C11 freestanding mode plus GAS/AT&T assembly.

## Boot

- Kernel protocol: Multiboot2
- Fast development boot: QEMU `-kernel`
- Own bootloader image: two-stage BIOS bootloader, stage 2 in C
- Optional compatibility image: Limine BIOS/UEFI ISO
- GRUB: not used

## Implemented

- Multiboot2 header and 32-bit to 64-bit long mode transition
- 4 GiB temporary identity map
- GDT, TSS, double-fault IST
- IDT entries for breakpoint, page fault, double fault, and timer IRQ
- ACPI RSDP to MADT LAPIC address discovery
- PIT-calibrated LAPIC periodic timer
- UART and VGA text output
- Interrupt-safe spin mutex and counting semaphore
- Multiboot2 memory-map parsing
- Bump physical frame allocator
- High virtual-address heap mapping
- Fixed-capacity priority scheduler with context switching
- Custom BIOS stage1 + C stage2 ELF loader
- Limine ISO/USB generation path

## Build Targets

- `make check`: syntax-only C validation
- `make build`: kernel ELF
- `make run`: QEMU direct `-kernel`
- `make bootloader`: build CSMOS custom bootloader pieces
- `make bios-img`: create raw image using CSMOS custom bootloader
- `make run-bios-img`: QEMU boot through custom bootloader
- `make usb-bios DEVICE=/dev/...`: write raw custom boot image to USB
- `make limine`: fetch/build Limine binary branch
- `make iso`: create BIOS/UEFI Limine ISO
- `make run-iso`: QEMU BIOS ISO boot
- `make run-uefi`: QEMU UEFI ISO boot
- `make usb DEVICE=/dev/...`: write ISO to USB after confirmation

## Real Hardware Caveats

- Secure Boot must be disabled unless you add your own signing/enrollment flow.
- VGA text output is available, but UEFI-only firmware may need framebuffer
  support for robust display output.
- The kernel is not yet a disk installer. It can boot from USB, but it does not
  install itself to internal storage.
