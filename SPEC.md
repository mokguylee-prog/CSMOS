# CSMOS 명세

## 목표

C11 freestanding 모드 + GAS/AT&T 어셈블리로 만든 x86-64 베어메탈 RTOS 커널.

## 부팅

- 커널 프로토콜: Multiboot2
- 빠른 개발 부팅: QEMU `-kernel`
- 자체 부트로더 이미지: 2단계 BIOS 부트로더, stage 2는 C
- optional 호환 이미지: Limine BIOS/UEFI ISO
- GRUB: 사용하지 않음

## 구현 완료 (Phase A)

- ✅ A-1: 커널 기반 (VGA/UART, GDT/TSS, IDT, heap, frame allocator, scheduler)
- ✅ A-4: ACPI MADT LAPIC/IOAPIC, PIT 보정 LAPIC 주기 타이머, 8259 PIC remask
- ✅ A-5: PS/2 8042 키보드 (Set 2 scancode → ASCII, ring buffer, shell 연동)
- ✅ A-6: DMA 공통 메모리 API (dma_alloc_contiguous, mmio_map_uncached, PAT UC)
- ✅ A-7: PCI config I/O (0xCF8/0xCFC), BAR 읽기, bus master, `pci` shell 명령
- ✅ A-8: Payload 헤더(`CsmosImgHeader`, CRC32) + Python 이미지 빌더 + Makefile 타깃
- ✅ A-9: UEFI 부트로더 (es_64 in sym, ELF at p_paddr, MBI handoff → _start_uefi)
- ✅ A-3: Shell (help, clear, mem, uptime, reboot, halt, pci), PS/2 + UART 입력
- ✅ A-10: xHCI USB HID 키보드 드라이버 (실물 하드웨어 입력용, polling, per-endpoint TRB ring)
- ✅ A-11: macOS Swift/SwiftUI USB 작성 GUI 앱 (tools/csmos-usb-writer/)
- ✅ 자체 BIOS/C 부트로더 + Limine ISO/USB 경로
## 미구현 (Phase A 후반)

- UEFI 부트로더: BOOTX64.EFI 빌드에 `x86_64-unknown-uefi` 타겟 LLVM 필요

## 미구현 (Phase B)

- NVMe/AHCI 블록 디바이스 드라이버
- 블록 디바이스 추상화 계층
- 내장 디스크 설치기
- SSD 단독 부팅 검증

## 빌드 타깃

- `make check`: 문법 검사 전용 C 검증
- `make build`: 커널 ELF
- `make run`: QEMU 직접 `-kernel`
- `make bootloader`: CSMOS 커스텀 부트로더 구성 요소 빌드
- `make bios-img`: CSMOS 커스텀 부트로더로 raw 이미지 생성
- `make run-bios-img`: 커스텀 부트로더로 QEMU 부팅
- `make usb-bios DEVICE=/dev/...`: raw 커스텀 부트 이미지를 USB에 기록
- `make limine`: Limine 바이너리 브랜치 가져오기/빌드
- `make iso`: BIOS/UEFI Limine ISO 생성
- `make run-iso`: QEMU BIOS ISO 부팅
- `make run-uefi`: QEMU UEFI ISO 부팅
- `make usb DEVICE=/dev/...`: 확인 후 ISO를 USB에 기록

## 실하드웨어 유의사항

- 자체 서명/등록 절차를 추가하지 않는 한 Secure Boot를 비활성화해야 한다.
- VGA text 출력이 가능하다. framebuffer 콘솔은 부팅 경로가 Multiboot2 RGB
  framebuffer 태그를 제공할 때 동작한다. 커스텀 BIOS 부트로더는 아직 그
  태그를 제공하지 않는다.
- 커널은 아직 디스크 설치기가 아니다. USB에서 부팅할 수 있지만 내부
  스토리지에 자신을 설치하지는 않는다.
