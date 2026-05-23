# CSMOS TODO

## Verification

- [ ] Install cross compiler and run `make build`
- [ ] Install QEMU and run `make run`
- [ ] Run `make limine`
- [ ] Run `make iso`
- [ ] Run `make run-iso`
- [ ] Run `make run-uefi`
- [ ] Write USB with `make usb DEVICE=/dev/diskX`
- [ ] Run `make bootloader`
- [ ] Run `make bios-img`
- [ ] Run `make run-bios-img`
- [ ] Write custom BIOS image with `make usb-bios DEVICE=/dev/diskX`
- [ ] Boot a laptop with Secure Boot disabled

## Boot And Hardware

- [x] Remove GRUB from active image path
- [x] Add Limine BIOS/UEFI ISO path
- [x] Add first custom BIOS bootloader path
- [x] Add USB writer safety prompt
- [x] Add VGA text output mirror
- [ ] Add PIC masking
- [ ] Add IOAPIC routing
- [ ] Add framebuffer output for UEFI-only laptops
- [ ] Add keyboard input
- [ ] Add storage driver support

## Kernel

- [ ] Replace bump frame allocator with reusable allocator
- [ ] Replace bump heap with `kmalloc`/`kfree`
- [ ] Add task sleep timers
- [ ] Add stack guard pages
- [ ] Add RTOS scheduling policies such as EDF or rate-monotonic
