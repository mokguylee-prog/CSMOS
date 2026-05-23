# SMOS to CSMOS Port Map

Generated source directories such as `../SMOS/target` and nested repository
metadata such as `../SMOS/kernel/.git` were intentionally excluded. The source
and project files were converted as follows.

Portable project decisions are tracked in `docs/PROJECT_MEMORY.md`.

| Rust SMOS source | CSMOS equivalent |
|---|---|
| `Cargo.toml`, `kernel/Cargo.toml`, `.cargo/config.toml`, `rust-toolchain.toml`, `Makefile` | `Makefile`, `README.md` |
| `grub/grub.cfg` | Replaced by `limine.conf`; GRUB is not used by CSMOS |
| `Dockerfile.grub` | Removed; `make limine` fetches Limine into `third_party/limine` |
| `scripts/check-device.sh` | `scripts/check-device.sh` |
| `bootloader/src/main.rs` | `bootloader/src/main.c` |
| Custom bootloader follow-up | `bootloader/bios/stage1.S`, `bootloader/bios/stage2_entry.S`, `bootloader/bios/stage2.ld` |
| `kernel/src/main.rs` | `kernel/src/main.c` |
| `kernel/src/arch/mod.rs`, `kernel/src/arch/x86_64/mod.rs` | `kernel/include/smos/arch/x86_64/arch.h`, `kernel/src/arch/x86_64/arch.c` |
| `kernel/src/arch/x86_64/boot.rs`, `boot.s` | `kernel/src/arch/x86_64/boot.s` |
| `kernel/src/arch/x86_64/context.rs` | `kernel/include/smos/arch/x86_64/context.h`, `kernel/src/arch/x86_64/context.S` |
| `kernel/src/arch/x86_64/gdt.rs` | `kernel/include/smos/arch/x86_64/gdt.h`, `kernel/src/arch/x86_64/gdt.c` |
| `kernel/src/arch/x86_64/idt.rs` | `kernel/include/smos/arch/x86_64/idt.h`, `kernel/src/arch/x86_64/idt.c`, `kernel/src/arch/x86_64/isr.S` |
| `kernel/src/arch/x86_64/lapic.rs` | `kernel/include/smos/arch/x86_64/lapic.h`, `kernel/src/arch/x86_64/lapic.c` |
| `kernel/src/arch/x86_64/pit.rs` | `kernel/include/smos/arch/x86_64/pit.h`, `kernel/src/arch/x86_64/pit.c` |
| `kernel/src/arch/x86_64/acpi.rs` | `kernel/include/smos/arch/x86_64/acpi.h`, `kernel/src/arch/x86_64/acpi.c` |
| `kernel/src/arch/x86_64/linker.ld` | `kernel/src/arch/x86_64/linker.ld` |
| `kernel/src/drivers/mod.rs`, `drivers/uart/mod.rs` | `kernel/include/smos/drivers/uart.h`, `kernel/src/drivers/uart/uart.c` |
| Laptop-visible console follow-up | `kernel/include/smos/drivers/vga.h`, `kernel/src/drivers/vga/vga.c` |
| `kernel/src/memory/mod.rs` | `kernel/include/smos/memory/memory.h`, `kernel/src/memory/memory.c` |
| `kernel/src/memory/frame_allocator.rs` | `kernel/include/smos/memory/frame_allocator.h`, `kernel/src/memory/frame_allocator.c` |
| `kernel/src/memory/heap.rs` | `kernel/include/smos/memory/heap.h`, `kernel/src/memory/heap.c` |
| `kernel/src/memory/multiboot.rs` | `kernel/include/smos/memory/multiboot.h`, `kernel/src/memory/multiboot.c` |
| `kernel/src/memory/paging.rs` | `kernel/include/smos/memory/paging.h`, `kernel/src/memory/paging.c` |
| `kernel/src/scheduler/mod.rs` | `kernel/include/smos/scheduler/scheduler.h`, `kernel/src/scheduler/scheduler.c` |
| `kernel/src/scheduler/task.rs` | `kernel/include/smos/scheduler/task.h`, `kernel/src/scheduler/task.c` |
| `kernel/src/scheduler/queue.rs` | `kernel/include/smos/scheduler/queue.h`, `kernel/src/scheduler/queue.c` |
| `kernel/src/sync/mod.rs`, `sync/mutex.rs` | `kernel/include/smos/sync/mutex.h`, `kernel/src/sync/mutex.c` |
| `kernel/src/sync/semaphore.rs` | `kernel/include/smos/sync/semaphore.h`, `kernel/src/sync/semaphore.c` |
| `SPEC.md`, `TODO.md`, `CLAUDE.md` | `docs/SPEC.md`, `docs/TODO.md`, `docs/PORTING.md` |

Notes:

- The Rust `x86_64`, `uart_16550`, `spin`, and `linked_list_allocator` crate
  usages were replaced with local C/ASM implementations.
- The C task queue rebases saved stack pointers when copying `Task` structs.
  This preserves the original queue-by-value design while avoiding stale stack
  addresses after a C struct copy.
- The boot path enables `EFER.NXE` before using no-execute heap mappings.
- ISO/USB support follows the real-hardware goal from updated SMOS, but uses
  Limine instead of GRUB. The generated image is `csmos.iso` and the kernel is
  loaded from `/boot/csmos.elf`.
- The custom bootloader path is separate from Limine: it builds `csmos-bios.img`
  with a 512-byte BIOS stage 1 and a C stage 2 ELF loader.
