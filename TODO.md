# CSMOS 할 일

최종 목표는 Phase A와 Phase B를 모두 완료하는 것이다.

- Phase A / 방법 2: live USB 자체 부팅으로 `csmos> ` Shell 도달.
- Phase B / 방법 1: USB installer로 SSD에 설치한 뒤 SSD 단독 부팅으로
  `csmos> ` Shell 도달.

구현 순서는 Phase A 먼저, Phase B 다음이다. 자세한 계획은 `Plan.md`,
결정 기록은 `docs/PROJECT_MEMORY.md` 참조.

## 부팅 순서

CSMOS는 두 부팅 경로를 가진다. 둘 다 최종적으로 `kernel_main`에 도달해
같은 초기화 순서를 거쳐 Shell로 진입한다.

### 공통 커널 초기화 (kernel_main 이후)

```
커널 진입 (boot.s _start, 32비트)
  -> page table 구성 + long mode 전환
  -> _start64 -> kernel_main(mbi)
       1. vga_init / framebuffer_init / uart_init   (출력)
       2. arch_x86_64_init   (GDT, IDT, LAPIC, ACPI, PIT 타이머)
       3. memory_init        (Multiboot2 mmap, frame 할당, heap)
       4. scheduler_init     (우선순위 큐 + context switch)
       5. [할 일] PIC 마스킹 / IOAPIC routing
       6. [할 일] 입력 초기화 (serial in, PS/2 keyboard)
       7. [할 일] shell_run -> "csmos> "
```

### 경로 A: BIOS (legacy / CSM, 현재 동작)

```
BIOS POST
  -> stage1 (LBA 0, 0x7c00, 512B)
       - A20 활성화
       - INT 13h 로 payload 를 0x10000 에 적재
       - protected mode 진입 -> stage2 (0x10000)
  -> stage2 (C)
       - 0x20000 의 커널 ELF 파싱
       - PT_LOAD 세그먼트를 물리주소에 복사
       - 최소 Multiboot2 정보 생성 (현재 128MiB 고정)
       - EAX=0x36d76289, EBX=mbi 로 커널 진입점 점프
  -> [공통 커널 초기화]
```

### 경로 B: UEFI (Intel 노트북 주 경로, 구현 예정)

```
UEFI 펌웨어 (Secure Boot 끔)
  -> ESP(FAT32)/EFI/BOOT/BOOTX64.EFI  (CSMOS UEFI 로더)
       - GOP framebuffer 획득
       - memory map 획득
       - 커널 ELF 로드
       - ExitBootServices
       - Multiboot2 호환 정보(또는 CSMOS boot info) 생성
       - 커널 진입점 점프
  -> [공통 커널 초기화]   (UEFI 는 VGA text 없음 -> framebuffer 가 기본 출력)
```

### 경로별 메모

- BIOS 경로는 framebuffer 태그를 아직 제공하지 않으므로 VGA text 가 기본 출력.
- UEFI 경로는 VGA text 가 없으므로 GOP framebuffer handoff 가 필수.
- 두 경로 모두 payload header 기반 image builder 로 고정 섹터 의존을 제거할 것.

## Phase A / 방법 2 작업

### 선결 / 입력

- [ ] PIC 마스킹
- [ ] IOAPIC routing
- [x] Serial 입력 (COM1 nonblocking read)
- [ ] PS/2 i8042 keyboard 드라이버 (IRQ1, scancode -> ASCII, ring buffer)
- [x] 콘솔 추상화 (커서, backspace, prompt 재출력, line echo)

### Shell

- [x] Shell 골격 + `csmos> ` 프롬프트
- [ ] 명령: `help`, `clear`, `mem`, `uptime`, `reboot`, `halt`
- [ ] (선택) 가벼운 PCI enumeration + `pci` 명령

### 부트로더 / 이미지

- [ ] payload header 기반 image builder + `make bios-live-img` /
      `make uefi-live-img`
- [ ] 자체 BIOS live boot (고정 STAGE2_SECTORS/BOOT_TOTAL_SECTORS 의존 축소)
- [ ] 자체 BIOS 로더가 framebuffer 제공 (VBE) — Limine 없이
- [ ] UEFI 빌드 체계 확정 (1차: clang/lld PE32+)
- [ ] 자체 UEFI 부트로더 (`BOOTX64.EFI`, GOP framebuffer, memory map)
- [ ] GPT + FAT32 ESP live USB 이미지

### USB 작성 GUI (macOS Swift)

- [ ] `tools/csmos-usb-writer/` Swift + SwiftUI 앱
- [ ] 이동식 디스크만 목록 표시 (내장/부팅 디스크 차단)
- [ ] diskutil 파싱으로 model/용량/`/dev/diskN` 표시
- [ ] 굽기 전 명시 확인 + 권한 상승 raw 쓰기 + 진행률
- [ ] 굽기 후 read-back 헤더 검증
- [ ] `make usb-writer` 빌드 타깃

### 키보드 폴백 (실물 노트북에서 PS/2 미노출 시)

- [ ] xHCI controller discovery
- [ ] USB control transfer + interrupt endpoint
- [ ] USB HID boot keyboard protocol

## Phase A / 방법 2 검증

- [ ] `make build`
- [ ] `make run` (QEMU `-kernel`)
- [ ] `make bios-live-img` / `make run-bios-live-usb-check`
- [ ] `make uefi-live-img` / `make verify-uefi-live-img`
- [ ] `make uefi-loader` / `make run-uefi-live-usb-check` (OVMF)
- [ ] `make run-uefi-live-usb-xhci`
- [ ] `make usb-writer` 빌드 후 GUI 로 USB 굽기 -> QEMU 루프백 부팅
- [ ] GUI 에서 내장 디스크가 대상 목록에 없는지 확인
- [ ] 실물 Intel 노트북: Secure Boot 끔 -> live USB 부팅 -> `csmos> `

## Phase B / 방법 1 작업

- [ ] PCI 스토리지 컨트롤러 탐지 (AHCI/NVMe)
- [ ] NVMe 드라이버 (폴링 우선, 하위 7단계 분해)
- [ ] AHCI 드라이버
- [ ] 공통 block device API
- [ ] payload header / install manifest
- [ ] 대상 SSD 선택 + boot source 보호 + destructive 확인
- [ ] SSD write (BIOS 레이아웃 / UEFI GPT+FAT32)
- [ ] `install` Shell 명령
- [ ] `make installer-img` / `make usb-installer`
- [ ] `make run-installer` / `make run-installer-nvme-check`
- [ ] `make run-installer-refuse-boot-source-check`
- [ ] `make run-installed-uefi-check`
- [ ] 실물 노트북 SSD 설치 후 SSD 단독 부팅 검증

## 완료된 항목

- [x] active 이미지 경로에서 GRUB 제거
- [x] Limine BIOS/UEFI ISO 경로 추가 (optional 호환/디버그)
- [x] 첫 커스텀 BIOS 부트로더 경로 추가
- [x] USB 작성 안전 확인 추가 (`scripts/check-device.sh`)
- [x] VGA text 출력 미러 추가
- [x] Multiboot2 RGB framebuffer용 D2Coding framebuffer 콘솔 추가

## 커널 일반 개선 (상시)

- [ ] bump frame 할당기를 재사용 가능한 할당기로 교체
- [ ] bump heap을 `kmalloc`/`kfree`로 교체
- [ ] task sleep 타이머 추가
- [ ] 스택 guard page 추가
- [ ] EDF, rate-monotonic 같은 RTOS 스케줄링 정책 추가
