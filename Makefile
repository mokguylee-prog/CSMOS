# CSMOS - x86-64 RTOS kernel build and image system

KERNEL      := build/csmos_kernel.elf
BOOT_IMG    := csmos-bios.img
STAGE1_BIN  := build/boot/stage1.bin
STAGE2_ELF  := build/boot/stage2.elf
STAGE2_BIN  := build/boot/stage2.bin
STAGE2_SECTORS ?= 128
BOOT_TOTAL_SECTORS ?= 768
KERNEL_MAX_SECTORS := $(shell expr $(BOOT_TOTAL_SECTORS) - $(STAGE2_SECTORS))
ISO         := csmos.iso
ISO_DIR     := isoroot
LIMINE_CFG  := limine.conf
LIMINE_DIR  ?= third_party/limine
LIMINE_BRANCH ?= v11.x-binary
LIMINE_BIN  ?= $(LIMINE_DIR)/limine

CROSS_CC    := $(shell command -v x86_64-elf-gcc 2>/dev/null || command -v x86_64-linux-gnu-gcc 2>/dev/null)
OBJCOPY     := $(shell command -v x86_64-elf-objcopy 2>/dev/null || command -v llvm-objcopy 2>/dev/null || command -v objcopy 2>/dev/null)

ifeq ($(origin CC),default)
  ifeq ($(CROSS_CC),)
    CC := cc
    TARGET_CFLAGS := -target x86_64-unknown-elf
    CROSS_READY := no
  else
    CC := $(CROSS_CC)
    TARGET_CFLAGS :=
    CROSS_READY := yes
  endif
else
  TARGET_CFLAGS :=
  CROSS_READY := yes
endif

ifeq ($(origin AS),default)
  AS := $(CC)
endif
HOST_CC     ?= cc
BOOT_CC     ?= cc
PYTHON3     ?= python3
QEMU        ?= qemu-system-x86_64

CFLAGS      := $(TARGET_CFLAGS) -std=gnu11 -ffreestanding -fno-stack-protector -fno-pic -m64 \
               -mno-red-zone -mcmodel=kernel -Wall -Wextra -Werror \
               -Ikernel/include
ASFLAGS     := $(TARGET_CFLAGS) -ffreestanding -m64 -Ikernel/include
LDFLAGS     := $(TARGET_CFLAGS) -T kernel/src/arch/x86_64/linker.ld -nostdlib -z max-page-size=0x1000
BOOT_CFLAGS := -target i386-unknown-elf -m32 -std=gnu11 -ffreestanding \
               -fno-stack-protector -fno-pic -fno-builtin -Wall -Wextra -Werror
BOOT_ASFLAGS := -target i386-unknown-elf -m32 -ffreestanding
BOOT_LDFLAGS := -target i386-unknown-elf -m32 -nostdlib -Wl,-T,bootloader/bios/stage2.ld

QEMU_FLAGS  := -no-reboot -no-shutdown -serial stdio -display none -m 128M
QEMU_EXPECT ?= csmos>
UNAME       := $(shell uname -s)

ifeq ($(UNAME),Darwin)
  BREW_QEMU    := $(shell brew --prefix qemu 2>/dev/null)
  OVMF_CODE    := $(BREW_QEMU)/share/qemu/edk2-x86_64-code.fd
  OVMF_VARS_RO := $(BREW_QEMU)/share/qemu/edk2-i386-vars.fd
  OVMF_VARS    := ovmf-vars.fd
  DD_BS        := 4m
  LLVM_PREFIX  := $(shell brew --prefix llvm 2>/dev/null)
  ifeq ($(LLVM_PREFIX),)
    UEFI_CC    ?= clang
  else
    UEFI_CC    ?= $(LLVM_PREFIX)/bin/clang
  endif
else
  OVMF_CODE    := /usr/share/ovmf/OVMF.fd
  OVMF_VARS    :=
  DD_BS        := 4M
  UEFI_CC      ?= clang
endif

MFORMAT     := $(shell command -v mformat 2>/dev/null)
MCOPY       := $(shell command -v mcopy 2>/dev/null)
LLVM_READOBJ := $(shell command -v llvm-readobj 2>/dev/null || test -n "$(LLVM_PREFIX)" && test -x "$(LLVM_PREFIX)/bin/llvm-readobj" && echo "$(LLVM_PREFIX)/bin/llvm-readobj")
XCODEBUILD  := $(shell command -v xcodebuild 2>/dev/null)

UEFI_CFLAGS := -target x86_64-unknown-uefi -ffreestanding \
               -fno-stack-protector -mno-red-zone -mno-mmx -mno-sse -mno-sse2 \
               -fshort-wchar -Wall -Wextra -Ibootloader/uefi
UEFI_LDFLAGS := -target x86_64-unknown-uefi -fuse-ld=lld -nostdlib \
                -Wl,-entry:efi_main -Wl,-subsystem:efi_application

C_SOURCES   := $(shell find kernel/src -name '*.c' | sort)
S_SOURCES   := $(shell find kernel/src -name '*.S' -o -name '*.s' | sort)
OBJECTS     := $(patsubst kernel/src/%,build/kernel/%.o,$(C_SOURCES)) \
               $(patsubst kernel/src/%,build/kernel/%.o,$(S_SOURCES))

.PHONY: all build require-cross require-objcopy require-device require-python require-qemu \
        require-mtools require-uefi-toolchain require-xcodebuild run check clean distclean \
        bootloader bios-img run-bios-img usb-bios limine iso run-iso run-uefi usb install-deps \
        bios-live-img run-bios-live-usb run-bios-live-usb-check plan-verify \
        uefi-loader uefi-live-img verify-uefi-live-img usb-writer

all: build

build: require-cross $(KERNEL)

require-cross:
ifeq ($(CROSS_READY),no)
	@echo "x86_64-elf-gcc or x86_64-linux-gnu-gcc is required for kernel linking."
	@echo "Run 'make install-deps' first."
	@echo "Use 'make check' for syntax-only validation with the local Clang fallback."
	@exit 1
endif

require-objcopy:
	@test -n "$(OBJCOPY)" || { \
	    echo "objcopy or llvm-objcopy is required for bootloader binary output."; \
	    echo "Run 'make install-deps' first."; \
	    exit 1; }

require-python:
	@command -v "$(PYTHON3)" >/dev/null 2>&1 || { \
	    echo "python3 is required."; \
	    echo "Run 'make install-deps' first."; \
	    exit 1; }

require-qemu:
	@command -v "$(QEMU)" >/dev/null 2>&1 || { \
	    echo "qemu-system-x86_64 is required for QEMU verification."; \
	    echo "Run 'make install-deps' first."; \
	    exit 1; }

require-mtools:
	@test -n "$(MFORMAT)" -a -n "$(MCOPY)" || { \
	    echo "mtools is required for FAT image creation (mformat and mcopy)."; \
	    echo "Run 'make install-deps' first."; \
	    exit 1; }

require-uefi-toolchain:
	@test -x "$(UEFI_CC)" || command -v "$(UEFI_CC)" >/dev/null 2>&1 || { \
	    echo "clang with x86_64-unknown-uefi support is required."; \
	    echo "Run 'make install-deps' first."; \
	    exit 1; }
	@test -n "$(LLVM_READOBJ)" || { \
	    echo "llvm-readobj is required to verify PE/COFF EFI output."; \
	    echo "Run 'make install-deps' first."; \
	    exit 1; }

require-xcodebuild:
	@test -n "$(XCODEBUILD)" || { \
	    echo "xcodebuild is required for the macOS USB writer app."; \
	    echo "Install Xcode command line tools first."; \
	    exit 1; }

require-device:
	@test -n "$(DEVICE)" || { \
	    echo ""; \
	    echo "Usage: make usb DEVICE=<path>"; \
	    echo ""; \
	    echo "macOS: diskutil list"; \
	    echo "       make usb DEVICE=/dev/disk2"; \
	    echo ""; \
	    echo "Linux: lsblk -d -o NAME,SIZE,MODEL"; \
	    echo "       make usb DEVICE=/dev/sdb"; \
	    echo ""; exit 1; }

$(KERNEL): $(OBJECTS)
	$(CC) $(LDFLAGS) -o $@ $^

build/kernel/%.c.o: kernel/src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

build/kernel/%.S.o: kernel/src/%.S
	@mkdir -p $(dir $@)
	$(AS) $(ASFLAGS) -c $< -o $@

build/kernel/%.s.o: kernel/src/%.s
	@mkdir -p $(dir $@)
	$(AS) $(ASFLAGS) -c $< -o $@

run: build
	qemu-system-x86_64 $(QEMU_FLAGS) -kernel $(KERNEL)

check:
	$(CC) $(CFLAGS) -fsyntax-only $(C_SOURCES)

bootloader: require-objcopy $(STAGE1_BIN) $(STAGE2_BIN)

$(STAGE1_BIN): bootloader/bios/stage1.S | require-objcopy
	@mkdir -p $(dir $@)
	$(BOOT_CC) $(BOOT_ASFLAGS) -DBOOT_TOTAL_SECTORS=$(BOOT_TOTAL_SECTORS) -c $< -o build/boot/stage1.o
	$(BOOT_CC) -target i386-unknown-elf -m32 -nostdlib -Wl,-Ttext,0x7c00 build/boot/stage1.o -o build/boot/stage1.elf
	$(OBJCOPY) -O binary build/boot/stage1.elf $@
	@test $$(wc -c < $@) -eq 512 || { echo "stage1 must be exactly 512 bytes"; exit 1; }

$(STAGE2_ELF): bootloader/bios/stage2_entry.S bootloader/src/main.c bootloader/bios/stage2.ld
	@mkdir -p $(dir $@)
	$(BOOT_CC) $(BOOT_ASFLAGS) -c bootloader/bios/stage2_entry.S -o build/boot/stage2_entry.o
	$(BOOT_CC) $(BOOT_CFLAGS) -c bootloader/src/main.c -o build/boot/stage2_main.o
	$(BOOT_CC) $(BOOT_LDFLAGS) build/boot/stage2_entry.o build/boot/stage2_main.o -o $@

$(STAGE2_BIN): $(STAGE2_ELF) | require-objcopy
	$(OBJCOPY) -O binary $< $@
	@test $$(wc -c < $@) -le $$(expr $(STAGE2_SECTORS) \* 512) || { \
	    echo "stage2 is larger than $(STAGE2_SECTORS) sectors"; exit 1; }

bios-img: build bootloader
	@kernel_sectors=$$(( ($$(wc -c < $(KERNEL)) + 511) / 512 )); \
	test $$kernel_sectors -le $(KERNEL_MAX_SECTORS) || { \
	    echo "kernel is too large for the fixed BIOS payload window"; exit 1; }
	@rm -f $(BOOT_IMG)
	@truncate -s 64M $(BOOT_IMG)
	dd if=$(STAGE1_BIN) of=$(BOOT_IMG) bs=512 conv=notrunc
	dd if=$(STAGE2_BIN) of=$(BOOT_IMG) bs=512 seek=1 conv=notrunc
	dd if=$(KERNEL) of=$(BOOT_IMG) bs=512 seek=$$(expr 1 + $(STAGE2_SECTORS)) conv=notrunc
	@echo "[IMG] $(BOOT_IMG)"

run-bios-img: bios-img
	qemu-system-x86_64 $(QEMU_FLAGS) -drive format=raw,file=$(BOOT_IMG)

bios-live-img: bios-img

run-bios-live-usb: bios-live-img
	$(QEMU) $(QEMU_FLAGS) -drive format=raw,file=$(BOOT_IMG)

run-bios-live-usb-check: require-python require-qemu bios-live-img
	$(PYTHON3) tools/qemu-verify.py --mode bios --image $(BOOT_IMG) --expect "$(QEMU_EXPECT)"

UEFI_SRCS := $(wildcard bootloader/uefi/*.c)
UEFI_OBJS := $(patsubst bootloader/uefi/%.c,build/boot/uefi/%.o,$(UEFI_SRCS))

build/boot/uefi/%.o: bootloader/uefi/%.c
	@mkdir -p $(dir $@)
	$(UEFI_CC) $(UEFI_CFLAGS) -c $< -o $@

build/boot/BOOTX64.EFI: $(UEFI_OBJS)
	@mkdir -p $(dir $@)
	$(UEFI_CC) $(UEFI_LDFLAGS) -o $@ $^
	@echo "[UEFI] $@"

uefi-loader: require-uefi-toolchain build/boot/BOOTX64.EFI

uefi-live-img: require-python uefi-loader build
	$(PYTHON3) tools/mk_csmos_image.py --mode uefi-live \
	    --kernel $(KERNEL) \
	    --efi-loader build/boot/BOOTX64.EFI \
	    --out build/csmos-live-uefi.img --size 256M

verify-uefi-live-img: require-python uefi-live-img
	$(PYTHON3) tools/mk_csmos_image.py --verify --mode uefi-live \
	    --out build/csmos-live-uefi.img --kernel $(KERNEL)

usb-bios: require-device bios-img
	@bash scripts/check-device.sh "$(DEVICE)" "$(BOOT_IMG)"
	@if [ "$(UNAME)" = "Darwin" ]; then \
	    RDEV=$$(echo "$(DEVICE)" | sed 's|/dev/disk|/dev/rdisk|'); \
	    echo "[USB] unmounting $(DEVICE)..."; \
	    diskutil unmountDisk "$(DEVICE)" 2>/dev/null || true; \
	    echo "[USB] writing $(BOOT_IMG) -> $$RDEV"; \
	    dd if=$(BOOT_IMG) of="$$RDEV" bs=$(DD_BS); \
	    echo "[USB] ejecting $(DEVICE)..."; \
	    diskutil eject "$(DEVICE)" 2>/dev/null || true; \
	else \
	    echo "[USB] writing $(BOOT_IMG) -> $(DEVICE)"; \
	    dd if=$(BOOT_IMG) of="$(DEVICE)" bs=$(DD_BS) status=progress; \
	fi
	@sync
	@echo ""
	@echo "[USB] done. Safely remove the USB drive."

limine:
	@if [ ! -d "$(LIMINE_DIR)" ]; then \
	    echo "[LIMINE] fetching binary release branch '$(LIMINE_BRANCH)'..."; \
	    mkdir -p "$(dir $(LIMINE_DIR))"; \
	    git clone https://github.com/limine-bootloader/limine.git \
	        --branch="$(LIMINE_BRANCH)" --depth=1 "$(LIMINE_DIR)"; \
	fi
	@$(MAKE) -C "$(LIMINE_DIR)"
	@test -f "$(LIMINE_BIN)" || { echo "Missing $(LIMINE_BIN)"; exit 1; }
	@test -f "$(LIMINE_DIR)/limine-bios.sys" || { echo "Missing limine-bios.sys"; exit 1; }
	@test -f "$(LIMINE_DIR)/limine-bios-cd.bin" || { echo "Missing limine-bios-cd.bin"; exit 1; }
	@test -f "$(LIMINE_DIR)/limine-uefi-cd.bin" || { echo "Missing limine-uefi-cd.bin"; exit 1; }
	@test -f "$(LIMINE_DIR)/BOOTX64.EFI" || { echo "Missing BOOTX64.EFI"; exit 1; }

$(ISO_DIR)/boot/csmos.elf: build limine $(LIMINE_CFG)
	@mkdir -p $(ISO_DIR)/boot/limine $(ISO_DIR)/EFI/BOOT
	@cp $(KERNEL) $(ISO_DIR)/boot/csmos.elf
	@cp $(LIMINE_CFG) $(ISO_DIR)/limine.conf
	@cp $(LIMINE_CFG) $(ISO_DIR)/boot/limine/limine.conf
	@cp $(LIMINE_DIR)/limine-bios.sys $(ISO_DIR)/boot/limine/
	@cp $(LIMINE_DIR)/limine-bios-cd.bin $(ISO_DIR)/boot/limine/
	@cp $(LIMINE_DIR)/limine-uefi-cd.bin $(ISO_DIR)/boot/limine/
	@cp $(LIMINE_DIR)/BOOTX64.EFI $(ISO_DIR)/EFI/BOOT/BOOTX64.EFI

iso: $(ISO_DIR)/boot/csmos.elf
	@command -v xorriso >/dev/null 2>&1 || { \
	    echo ""; \
	    echo "xorriso is required to create the Limine ISO."; \
	    echo "Run 'make install-deps' first."; \
	    echo ""; exit 1; }
	@echo "[ISO] xorriso + Limine..."
	xorriso -as mkisofs -R -r -J \
	    -b boot/limine/limine-bios-cd.bin \
	    -no-emul-boot -boot-load-size 4 -boot-info-table \
	    -hfsplus -apm-block-size 2048 \
	    --efi-boot boot/limine/limine-uefi-cd.bin \
	    -efi-boot-part --efi-boot-image --protective-msdos-label \
	    $(ISO_DIR) -o $(ISO)
	$(LIMINE_BIN) bios-install $(ISO)
	@echo "[ISO] $(ISO) ($$(du -sh $(ISO) 2>/dev/null | cut -f1))"

run-iso: iso
	@echo "[QEMU] booting ISO (BIOS / Limine path)..."
	qemu-system-x86_64 $(QEMU_FLAGS) -cdrom $(ISO) -boot d

ifeq ($(UNAME),Darwin)
$(OVMF_VARS): $(OVMF_VARS_RO)
	@echo "[UEFI] copying writable OVMF vars..."
	cp $(OVMF_VARS_RO) $(OVMF_VARS)

run-uefi: iso $(OVMF_VARS)
	@test -f "$(OVMF_CODE)" || { \
	    echo ""; \
	    echo "OVMF not found at: $(OVMF_CODE)"; \
	    echo "Fix: brew install qemu"; \
	    echo ""; exit 1; }
	@echo "[QEMU] booting ISO (UEFI / Limine path)..."
	qemu-system-x86_64 $(QEMU_FLAGS) \
	    -drive if=pflash,format=raw,readonly=on,file="$(OVMF_CODE)" \
	    -drive if=pflash,format=raw,file="$(OVMF_VARS)" \
	    -cdrom $(ISO) -boot d
else
run-uefi: iso
	@test -f "$(OVMF_CODE)" || { \
	    echo ""; \
	    echo "OVMF not found at: $(OVMF_CODE)"; \
	    echo "Fix: sudo apt-get install ovmf"; \
	    echo "Or:  make run-uefi OVMF_CODE=/path/to/OVMF.fd"; \
	    echo ""; exit 1; }
	@echo "[QEMU] booting ISO (UEFI / Limine path)..."
	qemu-system-x86_64 $(QEMU_FLAGS) \
	    -bios "$(OVMF_CODE)" \
	    -cdrom $(ISO) -boot d
endif

usb: require-device iso
	@bash scripts/check-device.sh "$(DEVICE)" "$(ISO)"
	@if [ "$(UNAME)" = "Darwin" ]; then \
	    RDEV=$$(echo "$(DEVICE)" | sed 's|/dev/disk|/dev/rdisk|'); \
	    echo "[USB] unmounting $(DEVICE)..."; \
	    diskutil unmountDisk "$(DEVICE)" 2>/dev/null || true; \
	    echo "[USB] writing $(ISO) -> $$RDEV"; \
	    dd if=$(ISO) of="$$RDEV" bs=$(DD_BS); \
	    echo "[USB] ejecting $(DEVICE)..."; \
	    diskutil eject "$(DEVICE)" 2>/dev/null || true; \
	else \
	    echo "[USB] writing $(ISO) -> $(DEVICE)"; \
	    dd if=$(ISO) of="$(DEVICE)" bs=$(DD_BS) status=progress; \
	fi
	@sync
	@echo ""
	@echo "[USB] done. Safely remove the USB drive."

install-deps:
	@echo "[DEPS] installing CSMOS build and Limine image tools..."
	@if [ "$(UNAME)" = "Darwin" ]; then \
	    brew install qemu xorriso x86_64-elf-gcc x86_64-elf-binutils llvm mtools git make; \
	else \
	    sudo apt-get update; \
	    sudo apt-get install -y qemu-system-x86 xorriso mtools dosfstools ovmf clang lld gcc-x86-64-linux-gnu binutils git make; \
	fi
	@echo ""
	@echo "[DEPS] quick start:"
	@echo "  make check"
	@echo "  make build"
	@echo "  make iso"
	@echo "  make run-iso"
	@echo "  make run-uefi"
	@echo "  make usb DEVICE=/dev/diskX"

SWIFT_BUILD := swift build
SWIFT_BUILD_DIR := tools/csmos-usb-writer

USB_WRITER_RELEASE := $(shell swift build -c release --package-path $(SWIFT_BUILD_DIR) --show-bin-path 2>/dev/null || echo "$(SWIFT_BUILD_DIR)/.build/release")
USB_WRITER_APP := $(USB_WRITER_RELEASE)/CSMOSUSBWriter.app

usb-writer: require-xcodebuild
	$(SWIFT_BUILD) -c release --package-path $(SWIFT_BUILD_DIR)
	mkdir -p "$(USB_WRITER_APP)/Contents/MacOS" "$(USB_WRITER_APP)/Contents/Resources"
	cp "$(USB_WRITER_RELEASE)/CSMOSUSBWriter" "$(USB_WRITER_APP)/Contents/MacOS/CSMOSUSBWriter"
	cp "$(SWIFT_BUILD_DIR)/Info.plist" "$(USB_WRITER_APP)/Contents/Info.plist" 2>/dev/null || true
	@echo "[USB-WRITER] built: $(USB_WRITER_APP)"

run-usb-writer: usb-writer
	open "$(USB_WRITER_APP)"

plan-verify:
	@bash tools/plan-orchestrator/orchestrate.sh

clean:
	rm -rf build $(ISO_DIR) $(ISO) $(BOOT_IMG) $(OVMF_VARS)

distclean: clean
	rm -rf $(LIMINE_DIR)
