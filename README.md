# CSMOS — x86-64 Bare-Metal RTOS

CSMOS is a freestanding C11 + Assembly x86-64 RTOS kernel. It has its own
bootloader path and keeps Limine as an optional compatibility/debug path.

```
  ██████╗███████╗███╗   ███╗ ██████╗ ███████╗
 ██╔════╝██╔════╝████╗ ████║██╔═══██╗██╔════╝
 ██║     ███████╗██╔████╔██║██║   ██║███████╗
 ██║     ╚════██║██║╚██╔╝██║██║   ██║╚════██║
 ╚██████╗███████║██║ ╚═╝ ██║╚██████╔╝███████║
  ╚═════╝╚══════╝╚═╝     ╚═╝ ╚═════╝ ╚══════╝
  C Simple Minimal OS
```

## Boot Paths

Primary path:

- `bootloader/bios/stage1.S`: 512-byte BIOS stage 1.
- `bootloader/bios/stage2_entry.S`: protected-mode entry shim.
- `bootloader/src/main.c`: C stage 2 ELF loader.
- `bootloader/bios/stage2.ld`: stage 2 linker script.
- `make bios-img`: builds `csmos-bios.img`.
- `make run-bios-img`: boots the raw image in QEMU.
- `make usb-bios DEVICE=/dev/...`: writes the custom image to USB.

Optional path:

- `limine.conf`
- `make iso`
- `make run-iso`
- `make run-uefi`
- `make usb DEVICE=/dev/...`

GRUB is not used.

## Build

```sh
make install-deps
make check
make build
```

`make check` validates the kernel C sources. `make build` needs
`x86_64-elf-gcc` or `x86_64-linux-gnu-gcc`.

## Run

Fast QEMU path:

```sh
make run
```

Custom bootloader path:

```sh
make bootloader
make bios-img
make run-bios-img
```

Limine path:

```sh
make limine
make iso
make run-iso
make run-uefi
```

## USB

Identify the USB device:

```sh
diskutil list                  # macOS
lsblk -d -o NAME,SIZE,MODEL    # Linux
```

Write the custom BIOS image:

```sh
make usb-bios DEVICE=/dev/diskX
```

Write the optional Limine ISO:

```sh
make usb DEVICE=/dev/diskX
```

Both USB targets ask for `yes` before writing and erase the selected whole
device.

## Expected Log

```
CSMOS kernel booting...
CPU: GDT, IDT, LAPIC ready
Memory manager initialized
  heap: 1 MiB @ 0x444444440000
RTOS scheduler initialized
Boot complete. Entering idle loop.
```

## Project Memory

Agents should read [AGENTS.md](AGENTS.md) first. Persistent project decisions
are stored in [docs/PROJECT_MEMORY.md](docs/PROJECT_MEMORY.md).

Historical porting notes are tracked in `docs/PORTING.md`.
