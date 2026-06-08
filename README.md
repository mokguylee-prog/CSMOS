# CSMOS — x86-64 베어메탈 RTOS

CSMOS는 freestanding C11 + 어셈블리로 작성한 x86-64 RTOS 커널이다. 자체
부트로더 경로를 가지며, Limine은 optional 호환/디버그 경로로 유지한다.

```
  ██████╗███████╗███╗   ███╗ ██████╗ ███████╗
 ██╔════╝██╔════╝████╗ ████║██╔═══██╗██╔════╝
 ██║     ███████╗██╔████╔██║██║   ██║███████╗
 ██║     ╚════██║██║╚██╔╝██║██║   ██║╚════██║
 ╚██████╗███████║██║ ╚═╝ ██║╚██████╔╝███████║
  ╚═════╝╚══════╝╚═╝     ╚═╝ ╚═════╝ ╚══════╝
  C Simple Minimal OS
```

## 부팅 경로

기본 경로:

- `bootloader/bios/stage1.S`: 512바이트 BIOS stage 1.
- `bootloader/bios/stage2_entry.S`: protected mode 진입 shim.
- `bootloader/src/main.c`: C stage 2 ELF 로더.
- `bootloader/bios/stage2.ld`: stage 2 링커 스크립트.
- `make bios-img`: `csmos-bios.img` 빌드.
- `make run-bios-img`: QEMU에서 raw 이미지 부팅.
- `make usb-bios DEVICE=/dev/...`: 커스텀 이미지를 USB에 기록.

optional 경로:

- `limine.conf`
- `make iso`
- `make run-iso`
- `make run-uefi`
- `make usb DEVICE=/dev/...`

GRUB은 사용하지 않는다.

## 빌드

```sh
make install-deps
make check
make build
```

`make check`는 커널 C 소스를 검사한다. `make build`에는 `x86_64-elf-gcc`
또는 `x86_64-linux-gnu-gcc`가 필요하다.

## 콘솔 출력

커널 로그는 UART, VGA text mode, 그리고 부팅 경로가 RGB framebuffer를
제공할 때 Multiboot2 framebuffer 콘솔로 동시에 출력된다. framebuffer
콘솔은 `assets/fonts/D2Coding.ttf`에서 생성한 8x18 비트맵 폰트를 사용한다.

## 실행

빠른 QEMU 경로:

```sh
make run
```

커스텀 부트로더 경로:

```sh
make bootloader
make bios-img
make run-bios-img
```

Limine 경로:

```sh
make limine
make iso
make run-iso
make run-uefi
```

## USB

USB 디바이스 확인:

```sh
diskutil list                  # macOS
lsblk -d -o NAME,SIZE,MODEL    # Linux
```

커스텀 BIOS 이미지 기록:

```sh
make usb-bios DEVICE=/dev/diskX
```

optional Limine ISO 기록:

```sh
make usb DEVICE=/dev/diskX
```

두 USB 타깃 모두 기록 전에 `yes`를 묻고, 선택한 디바이스 전체를 지운다.

## 예상 로그

```
CSMOS kernel booting...
CPU: GDT, IDT, LAPIC ready
Memory manager initialized
  heap: 1 MiB @ 0x444444440000
RTOS scheduler initialized
Boot complete. Entering idle loop.
```

## 프로젝트 메모리

에이전트는 [AGENTS.md](AGENTS.md)를 먼저 읽어야 한다. 지속적인 프로젝트
결정 사항은 [docs/PROJECT_MEMORY.md](docs/PROJECT_MEMORY.md)에 저장된다.

과거 포팅 메모는 `docs/PORTING.md`에서 추적한다.
