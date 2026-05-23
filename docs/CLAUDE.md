# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Rules

- 코드를 구현하거나 수정할 때마다 반드시 `SPEC.md`의 해당 항목을 업데이트한다 (완료 체크, 미구현 목록 조정, 날짜 갱신).

## Project Overview

SMOS is an x86-64 bare-metal RTOS written in Rust + Assembly. It targets `x86_64-unknown-none` (no OS, no std) and is built with nightly Rust. The kernel entry point is `kernel_main` in `kernel/src/main.rs`.

## Commands

All commands require nightly Rust and the `x86_64-unknown-none` target. The explicit flags are necessary because `.cargo/config.toml` uses unstable `-Z` keys that only work via `cargo +nightly`.

```sh
# First-time setup (macOS)
make install-deps

# Compile check (fast, no linking)
make check
# or directly:
cargo +nightly check -Z build-std=core,compiler_builtins,alloc --target x86_64-unknown-none -p smos_kernel

# Debug build
make build

# Run in QEMU (requires qemu-system-x86_64)
make run

# Release build + run
make run-release

# Clean
make clean
```

There is no test harness yet — the bare-metal target cannot run `cargo test` directly. Tests will require a QEMU-based integration harness.

## Architecture

### Boot sequence

`kernel_main` is the C ABI entry point called by the bootloader. It initialises subsystems in strict dependency order:

```
UART → GDT/IDT/LAPIC → Memory (heap) → Scheduler → idle loop (hlt)
```

No subsystem may call `kprintln!` before `drivers::uart::init()`, and no subsystem may allocate heap before `memory::init()`.

### Interrupt model

- IDT is set up in `arch/x86_64/idt.rs` with a dedicated IST stack for double-faults (stack index 0, allocated in `gdt.rs`).
- IRQ0 (vector 32) is the LAPIC periodic timer. Its handler calls `scheduler::tick()` then `lapic::end_of_interrupt()`. **EOI must always be the last action in any LAPIC-wired handler.**
- LAPIC base address is hardcoded to `0xFEE0_0000`. A production implementation must read the MADT from ACPI tables.

### Scheduler

`scheduler::SCHEDULER` is a `spin::Mutex<Scheduler>` holding a `ReadyQueue` (fixed 64-slot array, no heap) and the current task's `TaskId`. `tick()` is called from the timer ISR — it must not block or allocate.

`Task` embeds its own stack (`[u8; 16 KiB]`) inline. The initial RSP is primed with the entry function address so a future context-switch `ret` stub will jump to it. **The actual register save/restore (context switch) is not yet implemented** — `tick()` records the next task ID but does not switch CPU context.

### Memory layout

| Region | Address | Notes |
|--------|---------|-------|
| Kernel load | `0x10_0000` (1 MiB) | Linker script origin (`linker.ld`) |
| Kernel heap | `0x4444_4444_0000` | 1 MiB, `linked_list_allocator`. Pages at this VA must be mapped before `memory::init()` runs. |
| LAPIC MMIO | `0xFEE0_0000` | Hardcoded; needs ACPI/MADT validation |

### Sync primitives

`sync::KMutex` is a hand-rolled spinlock (not `spin::Mutex`) intended for kernel data paths where interrupt-disabling semantics will be added. `sync::Semaphore` is a counting semaphore backed by `AtomicI32`. Neither is interrupt-safe yet — holding one across an interrupt boundary will deadlock.

## Key constraints

- `#![no_std]` throughout; `alloc` is available after `memory::init()`.
- `panic = "abort"` in all profiles — there is no unwinding runtime.
- The linker script (`kernel/src/arch/x86_64/linker.ld`) is referenced via a relative path in `.cargo/config.toml`. Build must be invoked from the workspace root.
- `bootloader/` crate is a placeholder. The kernel currently has no bootloader integration (Multiboot2 header, Limine protocol, etc.) — `kernel_main` is never actually called yet.

## Current status & next steps

구현 완료:
- GDT/TSS, IDT, LAPIC 초기화
- UART 드라이버 (`kprint!` / `kprintln!`)
- 커널 힙 (`linked_list_allocator`, 1 MiB)
- 물리 프레임 범프 할당기 (골격)
- 우선순위 기반 스케줄러 큐 (64슬롯 고정 배열)
- 스핀락 Mutex / 카운팅 세마포어

미구현 (우선순위 순):
1. **부트로더 연결** — `bootloader/` 비어 있음, Limine 프로토콜 권장
2. **컨텍스트 스위치** — `scheduler::tick()`이 레지스터 저장/복원 없이 TaskId만 교체
3. **물리 메모리 맵 파싱** — 힙이 고정 VA 사용, 부트로더 메모리맵 연동 필요
4. **페이지 테이블** — 힙 VA `0x4444_4444_0000` 미매핑
5. **LAPIC 타이머 캘리브레이션** — PIT로 버스 클럭 측정 후 초기값 설정 필요

## 작업 선호도

- 구현 전 설계 검토를 우선한다.
- 한국어로 소통한다.
