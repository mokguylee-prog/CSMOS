# CLAUDE.md

이 파일은 이 저장소에서 작업하는 Claude Code(claude.ai/code)에게 지침을
제공한다.

## 규칙

- 코드를 구현하거나 수정할 때마다 반드시 `SPEC.md`의 해당 항목을 업데이트한다
  (완료 체크, 미구현 목록 조정, 날짜 갱신).
- 부트로더, 이미지, USB 동작을 바꾸기 전에 `docs/PROJECT_MEMORY.md`를
  검토하고 결정이 바뀌면 갱신한다.

## 프로젝트 개요

CSMOS는 C11 freestanding + GAS/AT&T 어셈블리로 작성한 x86-64 베어메탈
RTOS 커널이며, SMOS(Rust)의 C/ASM 포팅이다. 커널 프로토콜은 Multiboot2이고,
커널 진입점은 `kernel/src/main.c`의 `kernel_main`이다(부트로더가 호출).

## 명령

빌드에는 `x86_64-elf-gcc` 또는 `x86_64-linux-gnu-gcc`가 필요하다.

```sh
# 최초 설정 (macOS)
make install-deps

# 문법 검사 (빠름, 링크 없음)
make check

# 디버그 빌드 (커널 ELF)
make build

# QEMU 직접 실행 (-kernel)
make run

# 커스텀 BIOS 이미지 빌드/실행
make bios-img
make run-bios-img

# 정리
make clean
```

아직 테스트 하니스는 없다 — 베어메탈 타깃은 직접 테스트를 실행할 수 없다.
테스트는 QEMU 기반 통합 하니스가 필요하다.

## 아키텍처

### 부팅 순서

`kernel_main`은 부트로더(자체 BIOS stage2 또는 `boot.s`의 long mode 전환)가
호출하는 C ABI 진입점이다. 엄격한 의존성 순서로 서브시스템을 초기화한다.

```
출력(VGA/framebuffer/UART) → arch(GDT/IDT/LAPIC/ACPI/PIT) → Memory(heap)
→ Scheduler → idle loop (hlt)
```

`uart_init()` 등 출력 초기화 전에는 `kprint`를 호출할 수 없고,
`memory_init()` 전에는 heap을 할당할 수 없다.

### 인터럽트 모델

- IDT는 `arch/x86_64/idt.c`에서 설정하며, double fault용 전용 IST 스택을
  둔다(`gdt.c`에서 할당).
- IRQ0(vector 32)는 LAPIC 주기 타이머다. 핸들러는 스케줄러 tick 후
  LAPIC EOI를 호출한다. **EOI는 LAPIC 연결 핸들러에서 항상 마지막 동작이다.**
- LAPIC base 주소는 ACPI RSDP → MADT 탐색으로 얻는다.

### 스케줄러

스케줄러는 고정 64슬롯 ready queue(heap 미사용)와 현재 task ID를 가진다.
타이머 ISR에서 tick이 호출되므로 block/alloc 하면 안 된다. context switch는
`arch/x86_64/context.S`에 구현되어 있어 레지스터 저장/복원으로 실제 CPU
컨텍스트를 교체한다.

### 메모리 레이아웃

| 영역 | 주소 | 비고 |
|--------|---------|-------|
| 커널 로드 | `0x10_0000` (1 MiB) | 링커 스크립트 origin (`linker.ld`) |
| 커널 heap | `0x4444_4444_0000` | 1 MiB. `memory_init()` 전에 해당 VA가 매핑되어야 함 |
| LAPIC MMIO | `0xFEE0_0000` | ACPI/MADT로 검증 |

### 동기화 프리미티브

커널 spin mutex와 counting semaphore가 인터럽트 안전하게 구현되어 있다.

## 주요 제약

- 전체가 freestanding이다: libc 없음, 호스트 런타임 없음. heap은
  `memory_init()` 이후 사용 가능.
- 링커 스크립트(`kernel/src/arch/x86_64/linker.ld`)는 빌드 시 참조되며
  워크스페이스 루트에서 빌드해야 한다.
- 자체 BIOS 부트로더(`bootloader/bios/`, `bootloader/src/main.c`)가 커널
  ELF를 로드하고 최소 Multiboot2 정보를 만들어 `kernel_main`을 호출한다.

## 현재 상태 및 다음 단계

자세한 구현/미구현 목록은 `SPEC.md`, 우선순위와 부팅 순서도는 `TODO.md`,
단계별 계획은 `Plan.md`를 정본으로 본다.

요약하면 GDT/TSS·IDT·LAPIC·ACPI·PIT 타이머, UART/VGA/framebuffer 출력,
heap·frame 할당기, 우선순위 스케줄러 + context switch, 동기화 프리미티브,
자체 BIOS 부트로더가 구현되어 있다. 다음 단계는 방법 2(live USB 부팅으로
`csmos> ` Shell 도달) 우선이며, Shell·키보드 입력·자체 UEFI 부트로더·
USB 작성 GUI가 남아 있다.

## 작업 선호도

- 구현 전 설계 검토를 우선한다.
- 한국어로 소통한다.
