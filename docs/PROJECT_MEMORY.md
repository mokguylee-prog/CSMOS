# CSMOS 프로젝트 메모리

이 파일은 저장소와 함께 이동해야 하는 프로젝트 결정 사항과 맥락을 저장한다.
아키텍처 방향이 바뀌면 이 파일을 갱신한다.

## 현재 방향

- CSMOS는 SMOS의 C/ASM 포팅이다.
- 프로젝트는 자체 부트로더를 가져야 한다.
- CSMOS의 active 부팅 경로에는 GRUB을 사용하지 않는다.
- Limine은 호환성/디버그용 optional 부팅 경로로만 남길 수 있다.
- Multiboot2 RGB framebuffer 부팅 경로용 framebuffer 콘솔 출력이 존재하며,
  `assets/fonts/D2Coding.ttf`에서 생성한 비트맵 폰트를 사용한다.
- 루트 `README.md`는 CSMOS를 설명한다.
- 가져온 SMOS 문서는 현재 이 저장소에 보관하지 않는다.
- CSMOS 고유 메모는 `CSMOS.md`, `SPEC.md`, `TODO.md`, 그리고 `docs/` 아래
  문서에 둘 수 있다.

## 범위 결정 (현재 우선순위)

- 최종 목표는 두 가지를 모두 달성하는 것이다.
  - 방법 2 / Phase A: live USB 자체 부팅으로 `csmos> ` Shell 도달.
  - 방법 1 / Phase B: USB installer로 SSD에 설치한 뒤 SSD 단독 부팅으로
    `csmos> ` Shell 도달.
- 구현 순서는 Phase A를 먼저 완료하고 Phase B를 이어서 진행한다. 방법 1은
  보류가 아니라 필수 후반부다.
- Phase B 전용 항목은 NVMe/AHCI 드라이버, 블록 디바이스 API, 설치기,
  SSD 설치 안전장치, 설치된 SSD 단독 부팅 검증이다.
- USB 작성 도구는 명령행 `dd` 대신 **macOS Swift + SwiftUI GUI 앱**으로
  제공한다. 위치는 `tools/csmos-usb-writer/`, 빌드는 `make usb-writer`.
  - 이동식 디스크만 노출하고 내장/부팅 디스크는 차단한다.
  - raw 디스크 쓰기는 권한 상승(Authorization Services 또는
    `diskutil`/`dd` 권한 상승 호출)으로 처리한다.
- 자세한 단계별 계획은 `Plan.md` 참조.

## 부트로더 계획

기본 경로:

- `bootloader/bios/stage1.S`: 512바이트 BIOS 부트 섹터.
- `bootloader/bios/stage2_entry.S`: protected mode 진입 shim.
- `bootloader/src/main.c`: C stage 2 부트로더.
- `bootloader/bios/stage2.ld`: stage 2 링커 스크립트.
- `make bootloader`: 부트로더 구성 요소 빌드.
- `make bios-img`: `csmos-bios.img` 생성.
- `make run-bios-img`: QEMU에서 raw 이미지 부팅.
- `make usb-bios DEVICE=/dev/...`: raw 커스텀 부트 이미지를 USB에 기록.

stage 1은 BIOS real mode 주소 `0x7c00`에서 시작하므로 반드시 어셈블리다.
stage 2는 실제 로더 로직을 C로 담는다.

현재 stage 2 목표:

- protected mode C stage2는 BIOS INT 13h/INT 15h를 직접 호출하지 않는다.
  디스크 읽기와 E820 수집은 real-mode stage1/stage1.5에서 끝낸다.
- real-mode loader가 raw 이미지 payload에서 stage2와 커널 ELF를 메모리에
  적재한다.
- `PT_LOAD` 세그먼트를 물리 주소에 복사한다.
- real-mode loader가 수집한 E820 기반 Multiboot2 정보 구조체를 만든다.
- `EAX = 0x36d76289`, `EBX = mbi`로 커널 진입점에 점프한다.

UEFI 자체 부트로더 계획:

- `BOOTX64.EFI`는 ESP의 `\EFI\CSMOS\csmos.elf`를 읽는다.
- 커널 ELF `PT_LOAD` 세그먼트는 `p_paddr` 기준으로 `AllocateAddress`에
  적재한다.
- UEFI loader는 `kernel_main`을 직접 호출하지 않고
  `kernel_entry64_from_uefi` trampoline으로 점프한다.
- UEFI Multiboot2-compatible handoff에는 memory map, framebuffer tag,
  ACPI RSDP tag를 포함한다.

optional 경로:

- `limine.conf`
- `make limine`
- `make iso`
- `make run-iso`
- `make run-uefi`
- `make usb DEVICE=/dev/...`

Limine은 커스텀 부트로더가 성숙해지는 동안 유용하므로 유지한다. 현재는
실용적인 framebuffer 경로도 제공한다. 커널이 1024x768x32 Multiboot2
framebuffer를 요청하고, framebuffer 태그가 있으면 D2Coding framebuffer
콘솔을 활성화한다.

## 문서 규칙

- 가져온 SMOS 문서가 로컬에 있다고 가정하지 않는다.
- `README.md`는 CSMOS를 설명해야 한다.
- `CSMOS.md`는 짧은 CSMOS 전용 빠른 시작 안내다.
- `docs/PORTING.md`는 Rust SMOS 파일을 CSMOS 파일에 매핑한다.
- `docs/booting-real-hardware.md`는 GRUB 없는 실하드웨어 경로를 설명한다.
- 나중에 SMOS 문서를 다시 가져오면 그 결정을 여기에 기록한다.

## 현재 검증 상태

검증됨:

- 커널 C 소스에 대해 `make check` 통과.
- Multiboot2 framebuffer 요청 태그 추가 후 `kernel/src/arch/x86_64/boot.s`
  컴파일됨.
- `bootloader/src/main.c` 32비트 freestanding 문법 검사 통과.
- `bootloader/bios/stage1.S` i386 어셈블리로 컴파일됨.
- `bootloader/bios/stage2_entry.S` i386 어셈블리로 컴파일됨.
- `make limine` Limine 가져오기/빌드 성공.

아직 검증 안 됨:

- `make bootloader` 최종 바이너리 출력 (당시 머신에 `objcopy` 또는
  `llvm-objcopy` 부재).
- `make build` (당시 머신에 `x86_64-elf-gcc` 또는 `x86_64-linux-gnu-gcc`
  부재).
- `make bios-img` 및 `make run-bios-img`.
- 실제 노트북 USB 부팅.

## 주요 제약

- 실제 커널 코드는 freestanding이다: libc 없음, 호스트 런타임 없음.
- 커스텀 BIOS 로더는 현재 고정 raw 디스크 레이아웃을 가정한다.
- 현재 실하드웨어 부팅 시도에서는 Secure Boot를 비활성화해야 한다.
- 노트북 가시성을 위해 VGA text 출력이 존재한다. Multiboot2 RGB framebuffer
  부팅 경로용 framebuffer 출력은 구현되었으나, 커스텀 BIOS 로더가 Limine
  없이 자체 framebuffer를 제공하려면 VBE/GOP 동등 handoff 작업이 더 필요하다.
- 완전한 내장 디스크 설치기는 아직 구현되지 않았다.
