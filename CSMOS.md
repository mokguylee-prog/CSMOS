# CSMOS

CSMOS는 SMOS의 C/ASM 포팅이다.

프로젝트 결정 사항과 이식 가능한 맥락은
[`docs/PROJECT_MEMORY.md`](docs/PROJECT_MEMORY.md)에 저장된다.

프로젝트는 두 부팅 경로를 가진다.

- `bios-img`: CSMOS 자체 2단계 BIOS 부트로더. stage 1은 512바이트 어셈블리
  부트 섹터이고, stage 2는 C로 커널 ELF를 로드한다.
- `iso`: optional Limine BIOS/UEFI Multiboot2 이미지. 유용한 호환/디버그
  경로로 유지한다.

GRUB은 사용하지 않는다.

## 빌드

```sh
make install-deps
make check
make build
```

## 자체 부트로더 경로

커스텀 부트로더 경로는 raw USB/HDD 형태의 이미지를 만든다.

```sh
make bootloader
make bios-img
make run-bios-img
make usb-bios DEVICE=/dev/diskX
```

현재 설계:

- stage 1: `bootloader/bios/stage1.S`
- stage 2 진입: `bootloader/bios/stage2_entry.S`
- stage 2 C 로더: `bootloader/src/main.c`
- stage 2 링커 스크립트: `bootloader/bios/stage2.ld`

stage 1은 고정 raw payload를 디스크에서 저메모리로 적재하고, 32비트
protected mode로 전환한 뒤 C stage 2 로더로 점프한다. stage 2는 커널
ELF를 파싱하고, 로드 가능한 세그먼트를 물리 주소에 복사하고, 최소
Multiboot2 정보 구조체를 만든 뒤, Multiboot2 부트 매직과 함께 커널
진입점으로 점프한다.

## Limine 경로

```sh
make run
make iso
make run-iso
make run-uefi
```

Limine/Multiboot2 경로는 RGB framebuffer를 제공할 수 있다. CSMOS는
1024x768x32 framebuffer를 요청하고, 해당 태그가 있으면 D2Coding 비트맵
framebuffer 콘솔로 커널 로그를 함께 출력한다.

## USB

```sh
diskutil list                  # macOS
lsblk -d -o NAME,SIZE,MODEL    # Linux

make usb DEVICE=/dev/diskX     # macOS 예시
make usb DEVICE=/dev/sdX       # Linux 예시
```

Limine ISO USB 기록:

```sh
make usb DEVICE=/dev/diskX
```

USB 타깃은 기록 전에 `yes`를 묻고, 선택한 디바이스 전체를 지운다.
