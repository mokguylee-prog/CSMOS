# SMOS → CSMOS 포팅 맵

`../SMOS/target` 같은 생성된 소스 디렉터리와 `../SMOS/kernel/.git` 같은
중첩 저장소 메타데이터는 의도적으로 제외했다. 소스와 프로젝트 파일은
다음과 같이 변환했다.

이식 가능한 프로젝트 결정 사항은 `docs/PROJECT_MEMORY.md`에서 추적한다.

| Rust SMOS 소스 | CSMOS 대응 |
|---|---|
| `Cargo.toml`, `kernel/Cargo.toml`, `.cargo/config.toml`, `rust-toolchain.toml`, `Makefile` | `Makefile`, `README.md` |
| `grub/grub.cfg` | `limine.conf`로 대체; CSMOS는 GRUB 미사용 |
| `Dockerfile.grub` | 제거; `make limine`이 Limine을 `third_party/limine`로 가져옴 |
| `scripts/check-device.sh` | `scripts/check-device.sh` |
| `bootloader/src/main.rs` | `bootloader/src/main.c` |
| 커스텀 부트로더 후속 작업 | `bootloader/bios/stage1.S`, `bootloader/bios/stage2_entry.S`, `bootloader/bios/stage2.ld` |
| `kernel/src/main.rs` | `kernel/src/main.c` |
| `kernel/src/arch/mod.rs`, `kernel/src/arch/x86_64/mod.rs` | `kernel/include/smos/arch/x86_64/arch.h`, `kernel/src/arch/x86_64/arch.c` |
| `kernel/src/arch/x86_64/boot.rs`, `boot.s` | `kernel/src/arch/x86_64/boot.s` |
| `kernel/src/arch/x86_64/context.rs` | `kernel/include/smos/arch/x86_64/context.h`, `kernel/src/arch/x86_64/context.S` |
| `kernel/src/arch/x86_64/gdt.rs` | `kernel/include/smos/arch/x86_64/gdt.h`, `kernel/src/arch/x86_64/gdt.c` |
| `kernel/src/arch/x86_64/idt.rs` | `kernel/include/smos/arch/x86_64/idt.h`, `kernel/src/arch/x86_64/idt.c`, `kernel/src/arch/x86_64/isr.S` |
| `kernel/src/arch/x86_64/lapic.rs` | `kernel/include/smos/arch/x86_64/lapic.h`, `kernel/src/arch/x86_64/lapic.c` |
| `kernel/src/arch/x86_64/pit.rs` | `kernel/include/smos/arch/x86_64/pit.h`, `kernel/src/arch/x86_64/pit.c` |
| `kernel/src/arch/x86_64/acpi.rs` | `kernel/include/smos/arch/x86_64/acpi.h`, `kernel/src/arch/x86_64/acpi.c` |
| `kernel/src/arch/x86_64/linker.ld` | `kernel/src/arch/x86_64/linker.ld` |
| `kernel/src/drivers/mod.rs`, `drivers/uart/mod.rs` | `kernel/include/smos/drivers/uart.h`, `kernel/src/drivers/uart/uart.c` |
| 노트북 가시 콘솔 후속 작업 | `kernel/include/smos/drivers/vga.h`, `kernel/src/drivers/vga/vga.c` |
| `kernel/src/memory/mod.rs` | `kernel/include/smos/memory/memory.h`, `kernel/src/memory/memory.c` |
| `kernel/src/memory/frame_allocator.rs` | `kernel/include/smos/memory/frame_allocator.h`, `kernel/src/memory/frame_allocator.c` |
| `kernel/src/memory/heap.rs` | `kernel/include/smos/memory/heap.h`, `kernel/src/memory/heap.c` |
| `kernel/src/memory/multiboot.rs` | `kernel/include/smos/memory/multiboot.h`, `kernel/src/memory/multiboot.c` |
| `kernel/src/memory/paging.rs` | `kernel/include/smos/memory/paging.h`, `kernel/src/memory/paging.c` |
| `kernel/src/scheduler/mod.rs` | `kernel/include/smos/scheduler/scheduler.h`, `kernel/src/scheduler/scheduler.c` |
| `kernel/src/scheduler/task.rs` | `kernel/include/smos/scheduler/task.h`, `kernel/src/scheduler/task.c` |
| `kernel/src/scheduler/queue.rs` | `kernel/include/smos/scheduler/queue.h`, `kernel/src/scheduler/queue.c` |
| `kernel/src/sync/mod.rs`, `sync/mutex.rs` | `kernel/include/smos/sync/mutex.h`, `kernel/src/sync/mutex.c` |
| `kernel/src/sync/semaphore.rs` | `kernel/include/smos/sync/semaphore.h`, `kernel/src/sync/semaphore.c` |
| `SPEC.md`, `TODO.md`, `CLAUDE.md` | `docs/SPEC.md`, `docs/TODO.md`, `docs/PORTING.md` |

메모:

- Rust의 `x86_64`, `uart_16550`, `spin`, `linked_list_allocator` crate
  사용은 로컬 C/ASM 구현으로 대체했다.
- C task 큐는 `Task` 구조체를 복사할 때 저장된 스택 포인터를 rebase한다.
  이는 원래의 큐 by-value 설계를 유지하면서, C 구조체 복사 후 stale 스택
  주소가 생기는 것을 방지한다.
- 부팅 경로는 no-execute heap 매핑을 쓰기 전에 `EFER.NXE`를 활성화한다.
- ISO/USB 지원은 갱신된 SMOS의 실하드웨어 목표를 따르되 GRUB 대신
  Limine을 쓴다. 생성 이미지는 `csmos.iso`이고 커널은 `/boot/csmos.elf`에서
  로드된다.
- 커스텀 부트로더 경로는 Limine과 별개다. 512바이트 BIOS stage 1과 C
  stage 2 ELF 로더로 `csmos-bios.img`를 빌드한다.
