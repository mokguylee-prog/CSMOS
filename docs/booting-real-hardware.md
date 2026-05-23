# CSMOS Real Hardware Booting

CSMOS does not use GRUB.

There are two boot paths:

- Custom BIOS image: `make bios-img`
- Optional Limine BIOS/UEFI ISO: `make iso`

The custom path is the project-owned bootloader. Limine is kept as a parallel
compatibility path while the in-house bootloader matures.

## Build An ISO

```sh
make install-deps
make build
make iso
```

This creates `csmos.iso`.

## Test In QEMU

```sh
make run-iso
make run-uefi
```

## Write A USB

macOS:

```sh
diskutil list
make usb DEVICE=/dev/diskX
```

Linux:

```sh
lsblk -d -o NAME,SIZE,MODEL
make usb DEVICE=/dev/sdX
```

For the custom BIOS image:

```sh
make usb-bios DEVICE=/dev/diskX
```

The USB target asks for `yes` before writing and erases the selected whole
device.

## Laptop Firmware

- Disable Secure Boot.
- Try UEFI first, then legacy/CSM mode if available.
- If the screen stays blank, use COM1 serial if the laptop or dock exposes it.
- VGA text output is mirrored by the kernel, but pure UEFI graphics-only
  machines may need a framebuffer driver later.

## Current Limits

This is a bootable OS image path, not a full installer for the internal disk.
Storage drivers, partitioning, filesystems, and an installation workflow are
still future work.
