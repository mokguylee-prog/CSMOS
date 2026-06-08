# opencode Handoff

이 문서는 CSMOS 작업을 opencode로 이어가기 위한 인수인계 메모다.

## 먼저 읽을 파일

opencode는 작업 시작 전에 아래 순서로 읽는다.

1. `AGENTS.md`
2. `docs/PROJECT_MEMORY.md`
3. `CSMOS.md`
4. `docs/PORTING.md`
5. `Plan.md`

핵심 방향:

- GRUB은 active boot path에 사용하지 않는다.
- CSMOS 자체 bootloader가 active path다.
- Limine은 optional compatibility/debug path로만 유지한다.
- 최종 목표는 두 가지 모두다.
  - Phase A / 방법 2: USB 자체 부팅으로 `csmos> ` Shell 도달.
  - Phase B / 방법 1: USB installer로 SSD에 설치 후 SSD 단독 부팅으로
    `csmos> ` Shell 도달.
- 구현 순서는 Phase A 먼저, Phase B 다음이다.
- bootloader, image, USB 동작 결정을 바꾸면 `docs/PROJECT_MEMORY.md`를 갱신한다.

## 현재까지 처리한 일

- `Plan.md`를 Phase A/Phase B 구조로 정리했다.
- `docs/PROJECT_MEMORY.md`와 `TODO.md`를 Phase A/Phase B 방향에 맞췄다.
- `tools/plan-orchestrator` 프롬프트 범위를 방법 2 전용에서 Phase A+B로 바꿨다.
- `bootloader/bios/stage1.S`의 잘못된 분기 `jz .done`을 `jz .read_done`으로 수정했다.
- `tools/qemu-verify.py`를 추가했다.
  - QEMU serial socket과 QMP로 `csmos> `, `commands:` 같은 마커를 자동 검증한다.
- `Makefile`에 검증/도구 target을 추가했다.
  - `require-python`
  - `require-qemu`
  - `require-mtools`
  - `require-uefi-toolchain`
  - `require-xcodebuild`
  - `bios-live-img`
  - `run-bios-live-usb`
  - `run-bios-live-usb-check`
- UART polling input을 추가했다.
  - `uart_try_getc()`
- 최소 Shell을 추가했다.
  - `kernel/include/smos/shell/shell.h`
  - `kernel/src/shell/shell.c`
  - 명령: `help`, `clear`, `mem`, `uptime`, `reboot`, `halt`
  - `help` 출력은 자동 검증용 `commands:` 마커를 포함한다.
- `kernel_main()`이 idle loop 대신 `shell_run()`으로 진입하도록 바꿨다.
- console abstraction을 추가했다.
  - `kernel/include/smos/console/console.h`
  - `kernel/src/console/console.c`
  - `console_clear()`, `console_backspace()`, `console_vprintf()`
- VGA/framebuffer backend에 clear/backspace API를 추가했다.

## 확인된 검증 상태

통과:

- `make check`
- `python3 -m py_compile tools/qemu-verify.py`
- `cc -target i386-unknown-elf -m32 -ffreestanding -DBOOT_TOTAL_SECTORS=768 -c bootloader/bios/stage1.S -o build/check/stage1.verify.o`

현재 환경에서 실패하지만 정상적인 이유가 있음:

- `make bootloader`
  - `objcopy` 또는 `llvm-objcopy`가 없어 실패한다.
- `make require-qemu`
  - `qemu-system-x86_64`가 없어 실패한다.
- `make require-mtools`
  - `mformat`/`mcopy`가 없어 실패한다.

필요하면 먼저:

```sh
make install-deps
```

## 다음 작업

`Plan.md`의 다음 순서인 **Phase A 4번**부터 진행한다.

목표:

- IDT callback 등록 구조 추가
- IRQ 32-47 공용 stub 추가
- PIC remap 후 masking
- ACPI MADT에서 IOAPIC/ISO 파싱 함수 추가
- IOAPIC redirection entry 설정
- timer tick 확인용 카운터 또는 로그 노출
- `make check` 통과

구현 시 주의:

- 현재 `idt_set_gate()`는 `kernel/src/arch/x86_64/idt.c` 내부 `static` 함수다.
  PS/2 IRQ 등 외부 IRQ를 추가하려면 callback table 또는 등록 API를 먼저 설계한다.
- 현재 `kernel/src/arch/x86_64/isr.S`는 제한된 ISR stub만 갖고 있다.
  IRQ 32-47 공용 stub를 추가해야 한다.
- LAPIC timer는 local APIC 경로이므로 IOAPIC 검증과 혼동하지 않는다.
- PS/2 keyboard는 다음 단계다. 이번 단계에서는 IRQ 인프라를 먼저 세운다.
- ACPI RSDP tag는 UEFI handoff에서 나중에 필수다. Phase A UEFI 작업 때 누락하지 않는다.

## opencode에 넣을 프롬프트

```text
AGENTS.md, docs/PROJECT_MEMORY.md, CSMOS.md, docs/PORTING.md, Plan.md, opencode.md를 읽고 현재 변경을 보존한 채 Plan.md Phase A 4번부터 순차 진행해라.

먼저 IDT callback 등록 구조, IRQ 32-47 공용 stub, PIC remap/masking, ACPI MADT IOAPIC/ISO parsing, IOAPIC redirection entry 설정을 구현해라.

작업 중 사용자/기존 에이전트 변경을 되돌리지 마라. GRUB은 사용하지 말고 Limine은 optional compatibility/debug path로만 유지해라. bootloader/image/USB 결정이 바뀌면 docs/PROJECT_MEMORY.md도 갱신해라.

완료 기준은 make check 통과다. QEMU/objcopy가 없으면 그 실패는 환경 제약으로 기록하라.
```

## 현재 워크트리 주의

현재 저장소에는 이미 여러 수정/추가 파일이 있다. 관련 없는 변경을 되돌리지 말고
현재 상태 위에서 이어서 작업한다.
