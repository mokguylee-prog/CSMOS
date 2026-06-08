# CSMOS USB 부팅 및 SSD 설치 계획

이 문서는 Intel 노트북에서 CSMOS를 실제로 사용하기 위한 구현 계획이다.
최종 목표는 두 가지를 모두 달성하는 것이다.

- 방법 2 (Phase A): CSMOS USB 자체를 부팅 디스크로 사용해 Shell까지 진입한다.
- 방법 1 (Phase B): CSMOS 설치 USB로 부팅한 뒤 노트북 SSD에 CSMOS를
  설치하고, USB를 제거한 뒤 SSD에서 부팅해 Shell까지 진입한다.

구현 순서는 **Phase A live USB 먼저, Phase B SSD 설치 그 다음**으로 고정한다.
Phase A가 먼저인 이유는 Shell, 자체 UEFI bootloader, USB image builder,
키보드 입력, QEMU 자동 검증이 Phase B 설치기의 선결 조건이기 때문이다.
하지만 Phase B는 보류가 아니라 이 계획의 필수 후반부다.

USB 작성 도구는 명령행 `dd` 대신 **macOS용 Swift GUI 프로그램**으로
제공한다(아래 "USB 작성 GUI 도구" 절 참조). 사용자는 이 GUI에서 USB를
선택하고 안전 확인 후 live USB 이미지를 굽는다.

실행 목표: 구현 AGENT가 사람이 단계마다 개입하지 않아도 아래 우선순위
목록을 처음부터 끝까지 순서대로 구현·검증해 Phase A와 Phase B 완료 기준을
모두 충족하도록 작성한다. 이를 위해 각 단계는 다음을 만족해야 한다.

- 선결 조건과 완료 기준이 명시되어 AGENT가 다음 단계로 넘어갈 시점을
  스스로 판단할 수 있다.
- 각 단계는 QEMU에서 자동 검증 가능한 성공 기준을 가진다(실물 노트북
  검증만 사람이 개입한다). 자동 검증 메커니즘은 아래 "QEMU 자동 검증
  규약"으로 통일한다.
- 결정이 필요한 항목(UEFI 빌드 체계 등)은 계획 안에 기본 선택지를 못 박아
  AGENT가 멈추지 않게 한다.

### QEMU 자동 검증 규약

상호작용용 `make run-*` target과 자동 검증용 `make run-*-check` target은
분리한다. 상호작용용 target은 기존처럼 사람이 보는 출력과 `-serial stdio`를
쓸 수 있다. 자동 검증용 target만 아래 규약을 따른다. AGENT는 종료 코드,
serial socket I/O, QMP 응답만으로 단계 통과 여부를 판정한다.

- 자동 검증 스크립트는 `tools/qemu-verify.py`에 단일 진입점으로 둔다.
  `sh`가 아니라 Python으로 작성해 macOS/Linux에서 socket I/O와 QMP JSON을
  안정적으로 처리한다.
- `tools/qemu-verify.py` 인자:
  - `--mode bios|uefi`
  - `--image <path>`
  - `--expect "csmos> "` 기본값
  - `--send "help\n"` 선택 입력
  - `--expect-after-send "commands:"` 선택 응답
  - `--qmp-key-script help` 선택 PS/2 또는 USB keyboard 주입 시나리오
  - `--timeout 30`
- 검증용 QEMU는 다음 장치를 사용한다.
  - `-display none`
  - `-no-reboot`
  - `-monitor none`
  - `-chardev socket,id=serial0,path=build/qemu-serial.sock,server=on,wait=off`
  - `-serial chardev:serial0`
  - `-qmp unix:build/qemu-qmp.sock,server=on,wait=off`
- `tools/qemu-verify.py`는 QEMU를 background로 실행한 뒤 serial socket에
  접속해 prompt를 기다린다. `--send`가 있으면 serial socket으로 실제
  문자열을 주입하고 `--expect-after-send`를 기다린다.
- PS/2 또는 USB keyboard 검증은 serial prompt만으로 통과시키지 않는다.
  `--qmp-key-script help`는 QMP `input-send-event`로 `help\n`에 해당하는
  키 이벤트를 보내고, serial 출력에서 `commands:` 응답을 확인해야 통과한다.
- timeout 안에 기대 문자열을 못 찾으면 QEMU pid를 종료하고 exit 1.
- 검증 전용 target은 `*-check` 접미사로 제공한다. 사람이 직접 보려는 경우는
  접미사 없는 `make run-*` target을 사용한다.

현재 CSMOS는 커널, Multiboot2 진입, VGA/UART/framebuffer 출력, 메모리 초기화,
스케줄러, 자체 BIOS stage1/stage2 로더, optional Limine ISO 경로를 갖고 있다.
그러나 Shell, 키보드 입력, 파일시스템 또는 부트 파티션 레이아웃은 아직
구현되어 있지 않다. 따라서 아래 항목은 단순 사용 절차가 아니라 구현 AGENT가
순서대로 완성해야 하는 작업 목록이다.

방법 2에 필요 없는 항목(SSD 스토리지 드라이버, 설치기 등)은 Phase B로
표시한다. Phase B 절은 Phase A 완료 뒤 이어서 구현한다.

## 공통 원칙

- GRUB은 사용하지 않는다.
- CSMOS의 active boot path는 프로젝트 자체 bootloader여야 한다.
- Limine은 호환성 확인과 디버깅용 optional path로만 둔다.
- bootloader, image, USB 동작을 바꾸는 구현을 시작하기 전후에
  `docs/PROJECT_MEMORY.md`를 검토하고 결정 변경 사항을 기록한다.
- root `README.md`는 CSMOS-facing 상태를 유지한다.
- imported SMOS 문서가 이 저장소에 있다고 가정하지 않는다.
- Intel 노트북은 UEFI 전용일 수 있다. legacy BIOS/CSM이 없는 경우 방법 1과
  방법 2 모두 자체 UEFI bootloader가 필요하다.
- Secure Boot는 초기 구현 범위에서 비활성화한다. Secure Boot 지원은 별도
  signing/enrollment 계획이 필요하다.

## 계획 보완: 선결 조건과 리스크 재평가

이 절은 초기 계획에서 비어 있거나 과소평가된 항목을 보완한다. 아래 항목은
세부 구현 절보다 우선해서 검토한다.

### A. 프로젝트 최종 완료 정의

- **Phase A 완료**는 방법 2에서 `csmos> ` Shell이 뜨고 키보드 입력으로
  명령을 실행할 수 있는 상태다. 여기에 더해 macOS Swift GUI로 live USB를
  구울 수 있어야 한다.
- **Phase B 완료**는 방법 1에서 USB installer로 부팅해 SSD에 CSMOS를
  설치하고, USB 제거 후 SSD 단독 부팅으로 `csmos> ` Shell이 뜨는 상태다.
- 프로젝트 최종 완료는 Phase A와 Phase B가 모두 완료된 상태다.
- Shell 위에 올라가는 추가 OS 기능(멀티태스킹 데모, 파일 명령, 네트워크
  등)은 이 계획의 범위가 아니다. 필요하면 별도 계획으로 분리한다.
- 즉 "방법 2 Shell 도달 + GUI USB 작성"은 중간 완료이고, SSD 설치/SSD
  부팅까지 끝나야 최종 완료다.

### B. 인터럽트 인프라는 입력/드라이버보다 먼저다

- PS/2 keyboard(IRQ1), NVMe/AHCI 인터럽트는 모두 IRQ 전달 경로가 먼저
  서야 동작한다. 현재 PIC masking과 IOAPIC routing은 미구현이다.
- 따라서 다음을 입력 드라이버 구현 **전에** 완료한다.
  - legacy 8259 PIC를 vector 0x20–0x2F로 remap한 뒤 전체 마스킹.
  - **ACPI MADT 파싱 확장(선결).** 현재 `kernel/src/arch/x86_64/acpi.c`의
    `acpi_find_lapic_address()`는 MADT 헤더의 `local_apic_address`만
    읽는다. 다음 두 함수를 IOAPIC routing 구현 전에 추가한다.
    - `bool acpi_find_ioapic(const uint8_t *mbi, uint64_t *out_ioapic_base,
      uint32_t *out_gsi_base);`  — MADT entry type 1(I/O APIC) 순회.
    - `bool acpi_find_iso(const uint8_t *mbi, uint8_t source_irq,
      uint32_t *out_gsi, uint16_t *out_flags);`  — MADT entry type 2
      (Interrupt Source Override) 순회. 일치하는 override가 없으면
      `*out_gsi = source_irq`로 둔다.
  - IOAPIC redirection table 설정으로 IRQ를 LAPIC vector로 라우팅.
  - LAPIC EOI 경로가 모든 IRQ 핸들러에서 정확히 동작하는지 확인.
- **IRQ ↔ vector 매핑(전 코드 공통 규약):**
  - IRQ0 (PIT/timer) → vector 32 (현행 유지)
  - IRQ1 (PS/2 keyboard) → vector 33
  - 이후 ISA IRQ_n → vector `32 + n`.
  - IOAPIC redirection entry와 `idt_set_gate()` 양쪽이 이 매핑을 따른다.
- **IOAPIC redirection entry 설정 규칙:**
  - 대상 vector: 위 매핑.
  - destination: LAPIC ID 0(physical mode).
  - trigger mode(bit 15): PS/2 등 ISA IRQ는 ACPI ISO에서 지정된 값을
    사용하고, override가 없으면 **edge(0)** 가 ISA 기본값이다. (참고:
    PS/2 IRQ1은 거의 항상 edge-triggered다. 만약 향후 level-triggered
    레거시 디바이스를 추가하면 EOI 규칙을 아래 항목대로 적용한다.)
  - polarity(bit 13): ISO 지정값 또는 ISA 기본 active-high(0).
  - mask(bit 16): **초기값은 1(masked)**. 해당 IRQ의 IDT gate가 등록된
    뒤에야 0으로 해제한다. 이 순서를 어기면 첫 인터럽트 발생 시
    `isr_dispatch`의 default 경로로 빠져 `kpanic`이 발생한다.
- **LAPIC EOI 타이밍 규칙:**
  - edge-triggered(LAPIC timer, PS/2 IRQ1): 핸들러 진입 직후 또는 핸들러
    본문이 짧다면 마지막에 `lapic_end_of_interrupt()`. 데이터 레지스터
    소비 순서가 중요한 경우(PS/2의 `inb(0x60)`) 데이터를 먼저 읽는다.
  - level-triggered IRQ: 디바이스 레지스터를 모두 소비해 line을 deassert
    한 뒤 **마지막에** EOI. 그렇지 않으면 IOAPIC가 즉시 재어서트해
    spurious 반복 인터럽트가 발생한다.
- NVMe/AHCI는 1차로 **폴링 모드**로 구현해 MSI/MSI-X 의존성을 미룬다.
  인터럽트 모드는 폴링이 안정화된 뒤 추가한다.

### C. 큰 덩어리 작업의 규모 재평가

우선순위 목록은 평탄하게 보이지만, 실제 규모는 균일하지 않다. Phase A에서는
아래 두 항목이 무게중심이고, Phase B에서는 NVMe/AHCI와 설치기가 무게중심이다.

- **자체 UEFI bootloader**: PE32+ 빌드 체계, GOP·memory map 획득,
  ExitBootServices, ELF 로드, 핸드오프.
- **USB HID/xHCI keyboard**: 현대 Intel 노트북은 내장 키보드를 PS/2로
  노출하지 않는 경우가 많다. 따라서 이는 폴백이 아니라 방법 2의 **사실상
  필수 경로**일 수 있다. xHCI controller, control transfer, interrupt
  endpoint, HID boot protocol을 포함한다.
- (Phase B) **NVMe driver**: admin/IO queue 구성, PRP 리스트,
  identify/namespace, read/write, (선택) MSI-X. SSD 설치 단계에서 다룬다.

### D. 베어메탈 디버깅 수단 확보

실제 노트북은 시리얼 포트가 없을 수 있어 부팅 실패 시 원인 파악이 가장
어렵다. 다음 디버깅 수단을 미리 마련한다.

- 화면 출력이 살아 있는 단계에서는 부팅 진행 상황을 단계별 마커로 출력한다.
- 화면조차 못 띄우는 초기 단계용으로 다음 중 하나를 준비한다.
  - POST code 출력(I/O port `0x80`)을 진단 디바이스로 관찰
  - 메인보드가 지원하면 USB-serial 또는 디버그 LED
  - QEMU에서 재현 가능한 최소 케이스를 먼저 확보해 노트북 변수와 분리
- 모든 단계에서 "QEMU에서 먼저 통과 → 그 다음 실물"을 강제한다.

## 현재 산출물 기준

현재 `make bios-img`의 최종 동작은 **미검증 상태**다. 이전에
`bootloader/bios/stage1.S`의 read loop가 존재하지 않는 `.done` 레이블로
분기하던 문제는 `.read_done`으로 수정되었다. 현재 확인된 즉시 선결은
`objcopy` 또는 `llvm-objcopy`가 설치되어야 `make bootloader`가 최종 binary
출력까지 진행된다는 점이다.

설계상의 구조(버그 수정 후 의도된 동작)는 다음과 같다.

- LBA 0: `bootloader/bios/stage1.S`
- LBA 1부터: `bootloader/bios/stage2.bin`
- stage2 뒤: `build/csmos_kernel.elf`

stage1은 BIOS INT 13h로 payload를 `0x10000`에 읽고 protected mode로
진입한다. stage2는 `0x20000`에 있는 kernel ELF를 읽어 `PT_LOAD` segment를
물리 주소에 복사한 뒤, 최소 Multiboot2 info를 만들고 kernel entry로 점프한다.

이 구조는 QEMU와 일부 legacy BIOS 장비에서는 출발점으로 쓸 수 있지만,
실제 Intel 노트북 SSD 설치와 USB 자체 Shell 부팅을 안정적으로 달성하려면
아래 공통 기반을 먼저 구현해야 한다.

## 공통 기반 구현 항목

### 1. Shell 도달 조건 정의

- `kernel/src/shell/` 또는 기존 구조에 맞는 `kernel/src/console/` 하위에
  interactive Shell을 추가한다.
- Shell은 최소한 다음 명령을 지원한다.
  - `help`: 명령 목록 출력
  - `clear`: VGA/framebuffer console 지우기
  - `mem`: memory map, heap, frame allocator 상태 출력
  - `uptime`: PIT/LAPIC tick 기반 uptime 출력
  - `pci`: PCI 장치 목록 출력 (선택, 가벼운 enumeration만)
  - `reboot`: keyboard controller 또는 ACPI reset으로 재부팅
  - `halt`: CPU halt loop 진입
  - (Phase B) `disk`: 감지된 storage device 목록 출력
  - (Phase B) `install`: SSD 설치 플로우 시작
- Shell prompt는 `csmos> `로 시작한다.
- QEMU에서 먼저 serial shell을 검증하고, 이후 노트북 화면/키보드 shell을
  검증한다.

### 2. 입력 드라이버

- serial input을 먼저 구현한다.
  - `kernel/include/smos/drivers/uart.h`에 nonblocking read API 추가
  - COM1 polling 기반으로 QEMU `-serial stdio`에서 입력 가능하게 구현
  - Shell bring-up의 1차 입력 경로로 사용
- PS/2 i8042 keyboard driver를 구현한다.
  - command/status port `0x64`, data port `0x60`.
  - IRQ1 handler 등록(vector 33, 보완 항목 B 매핑 따름).
  - **scancode set 2를 기본으로 구현한다(set 1은 사용하지 않는다).** 이유:
    BIOS 경로에서는 i8042 AT-to-XT 번역이 켜져 있어 set 1이 도착하지만,
    UEFI 부팅 경로(노트북 실물 필수 경로)에서는 번역이 꺼져 set 2가
    그대로 도착한다. 두 경로에서 코드를 통일하기 위해 set 2로 못 박는다.
  - 초기화 시퀀스:
    1. command 0x20으로 i8042 config byte를 읽고, bit 6(AT 번역)이 켜져
       있으면 command 0x60으로 bit 6=0으로 끈다.
    2. `0xF0 0x02`를 데이터 포트에 전송해 키보드에 set 2를 명시 요청하고
       ACK(`0xFA`)를 확인한다.
    3. config byte의 bit 0(IRQ1 enable)을 1로 설정한다.
  - set 2 → ASCII 변환 테이블을 드라이버 내부에 포함한다.
  - Shift, Backspace, Enter, printable ASCII 처리.
  - line discipline 또는 console input ring buffer 제공.
- PS/2 keyboard는 IRQ1을 쓰므로, 보완 항목 B(PIC/IOAPIC 라우팅)를 먼저
  완료해야 동작한다.
- Intel 노트북 내장 키보드가 PS/2로 노출되지 않는 경우가 많다. 따라서
  USB HID keyboard는 "후속 폴백"이 아니라 방법 2 노트북 단독 부팅의
  **사실상 필수 경로**로 간주한다. 다만 구현 순서상으로는 PS/2로 QEMU와
  serial을 먼저 검증한 뒤 착수한다.
  - 최소 xHCI controller discovery
  - control transfer, interrupt endpoint polling
  - boot keyboard protocol 또는 HID report parser
  - 규모가 NVMe에 준하므로 별도 하위 작업으로 분해해 추적한다.

### 3. 콘솔 계층 정리

- UART, VGA text, framebuffer를 묶는 console abstraction을 추가한다.
- 출력은 기존 `kprint` 흐름을 유지하되 Shell 입력 편집을 위해 다음 기능을
  제공한다.
  - cursor 위치 관리
  - backspace 처리
  - prompt 재출력
  - line buffer echo
- custom BIOS path는 현재 framebuffer tag를 제공하지 않으므로 VGA text를
  기본 화면 출력으로 사용한다.
- 주의: **UEFI 부팅 경로에는 VGA text mode가 존재하지 않는다.** UEFI에서는
  GOP framebuffer가 유일한 화면 출력 수단이므로, UEFI path에서는 VGA text를
  안전망으로 쓸 수 없다. 즉 UEFI loader가 GOP framebuffer handoff에
  실패하면 화면에 아무것도 나오지 않는다. 이 경우를 대비해 보완 항목 D의
  화면 외 디버깅 수단(serial/POST code)을 UEFI bring-up 전에 확보한다.
- UEFI path 구현 뒤에는 GOP framebuffer 정보를 **Multiboot2 framebuffer
  tag(type=8)** 와 호환되는 형태로 kernel에 전달한다. UEFI loader는
  `ExitBootServices` 직후 메모리에 다음 Multiboot2 tag를 합성한다.
  - tag header: `type=8`, `size=sizeof(framebuffer_tag)`.
  - 필드: `framebuffer_addr(uint64_t)`, `framebuffer_pitch(uint32_t)`,
    `framebuffer_width(uint32_t)`, `framebuffer_height(uint32_t)`,
    `framebuffer_bpp(uint8_t)`, `framebuffer_type(uint8_t)=1`(direct RGB),
    `reserved(uint16_t)=0`, RGB 채널 마스크/시프트.
  - GOP `PixelFormat`이 `PixelRedGreenBlueReserved8BitPerColor`이면 RGB
    채널 시프트 (R=0,G=8,B=16, mask=8), `PixelBlueGreenRedReserved8...`이면
    (R=16,G=8,B=0, mask=8)로 채운다. 그 외 포맷은 패닉(미지원).
  - 메모리 맵은 UEFI memory map을 Multiboot2 `mmap` tag(type=6)으로
    변환해 같은 info 구조체에 추가한다.
  - 이렇게 하면 `kernel_main(const uint8_t *mbi)` 시그니처와 기존
    `framebuffer_init_from_multiboot(mbi)` / `arch_x86_64_init(mbi)` /
    `memory_init(mbi)` 파싱 경로를 손대지 않고 UEFI 부팅을 지원한다.
- framebuffer 콘솔이 UEFI 경로의 기본 출력이 되도록 한다.

### 4. PCI와 스토리지 탐지

PCI enumeration은 Phase A의 xHCI USB keyboard와 Phase B의 NVMe/AHCI
스토리지 모두에 필요한 공통 선결이다. 따라서 선택 항목이 아니라 필수 공통
기반으로 구현한다.

- PCI config space 접근 계층을 구현한다.
  - legacy config I/O ports `0xCF8/0xCFC`
  - class/subclass/prog-if/vendor/device enumeration
  - 32-bit/64-bit BAR 해석
  - PCI capability list 순회
  - `pci_enable_bus_master(device)` 제공
  - MMIO BAR를 `mmio_map_uncached(phys, size)`로 매핑
- Phase A에서는 xHCI controller 탐지와 `pci` Shell 명령에 사용한다.
- Phase B에서는 storage controller를 감지한다.
  - AHCI SATA: class `0x01`, subclass `0x06`
  - NVMe: class `0x01`, subclass `0x08`
- Phase B에서 Intel 노트북 SSD는 NVMe일 가능성이 높으므로 NVMe 드라이버를
  우선 구현한다.
- Phase B의 NVMe 드라이버는 단일 작업이 아니라 아래 하위 작업으로
  분해해 추적한다.
  1. controller 레지스터 MMIO 매핑, reset, CC/CSTS로 enable
  2. DMA-safe contiguous page allocator로 admin submission/completion queue
     할당 및 등록
  3. PRP 리스트 구성
  4. `identify controller`, `identify namespace`로 용량/블록 크기 확인
  5. IO submission/completion queue 생성
  6. timeout/reset/error path 포함 read/write 명령으로 block API 충족
  7. (후속) MSI-X 인터럽트. 1차는 보완 항목 B에 따라 폴링으로 구현한다.
- QEMU 검증용으로 AHCI 또는 NVMe disk를 모두 추가한다.
  - AHCI: `qemu-system-x86_64 ... -device ahci -drive if=none,id=disk,file=...`
  - NVMe: `qemu-system-x86_64 ... -drive if=none,id=nvm,file=... -device nvme,drive=nvm,serial=...`

### 5. 블록 디바이스 API (Phase B)

- kernel 공통 block device 인터페이스를 만든다.
  - `block_read(device, lba, count, buffer)`
  - `block_write(device, lba, count, buffer)`
  - `block_flush(device)`
  - logical block size 확인
  - device size 확인
  - read-only 여부 확인
  - immutable `is_boot_source` 확인
- `BlockDevice`는 최소한 다음 필드를 가진다.
  - `id`
  - `kind` (`nvme`, `ahci`, `usb`, `ram`, `unknown`)
  - `model`
  - `block_size`
  - `block_count`
  - `is_boot_source`
  - `read`, `write`, `flush` 함수 포인터
- Phase B 선결 API:
  - `dma_alloc_contiguous(size, alignment, flags)` / `dma_free_contiguous`
  - `mmio_map_uncached(phys, size)`
  - `pci_enable_bus_master(device)`
- Shell `disk` 명령은 이 API 위에서 동작한다.
- 설치기는 특정 드라이버를 직접 호출하지 않고 block API만 사용한다.

### 6. 이미지와 디스크 레이아웃

초기 안정화 단계에서는 파일시스템 없는 raw boot layout을 유지하되,
구조체와 매직 값을 도입해 고정 크기 한계를 제거한다.

**이미지 분리 원칙(초기 구현 확정).** BIOS-only와 UEFI-only 이미지를
별도 산출물로 생성한다. hybrid MBR + GPT 단일 이미지는 초기 구현에서
도입하지 않는다.

- `csmos-bios.img` (`make bios-live-img`, 기존 `make bios-img` alias 유지):
  위 raw layout, BIOS 부팅 전용.
- `csmos-live-uefi.img` (`make uefi-live-img`): GPT + FAT32 ESP +
  CSMOS data partition, UEFI 부팅 전용.

권장 raw layout (BIOS 경로용 `csmos-bios.img`, UEFI 이미지의 data
partition 내부도 동일 포맷 사용):

- LBA 0: protective MBR 또는 BIOS boot sector
- LBA 1-2047: bootloader reserved area
- LBA 2048부터: CSMOS payload area (payload header가 선두)

**payload header(C struct, 확정).** `bootloader/common/image_format.h`에
다음 정의를 둔다. stage2(32-bit C), UEFI loader(64-bit C), image builder
(Python)가 모두 이 포맷을 공유한다.

```c
#define CSMOS_IMG_MAGIC "CSMOSIMG"     /* 8바이트, NUL 없음 */
#define CSMOS_IMG_VERSION 1u

#define CSMOS_BOOT_FLAG_LIVE       (1u << 0)
#define CSMOS_BOOT_FLAG_INSTALLER  (1u << 1)  /* Phase B installer */

typedef struct __attribute__((packed)) {
    uint8_t  magic[8];        /* offset  0: "CSMOSIMG" */
    uint32_t version;         /* offset  8: CSMOS_IMG_VERSION */
    uint32_t flags;           /* offset 12: CSMOS_BOOT_FLAG_* */
    uint64_t stage2_lba;      /* offset 16: payload 영역 내 LBA */
    uint32_t stage2_size;     /* offset 24: bytes */
    uint32_t _pad1;           /* offset 28: must be 0 */
    uint64_t kernel_lba;      /* offset 32: payload 영역 내 LBA */
    uint32_t kernel_size;     /* offset 40: bytes */
    uint32_t crc32;           /* offset 44: CRC32 with this field zeroed
                                  (poly 0xEDB88320, init 0xFFFFFFFF,
                                  refin/refout true, xorout 0xFFFFFFFF) */
} CsmosImgHeader;             /* total 48 bytes, little-endian */
```

Python `mk_csmos_image.py`는 `struct.pack("<8sIIQIIQII", ...)` 형식으로
같은 바이트 레이아웃을 생성한다. checksum 후보 중 **CRC32로 확정**한다.
CRC 계산 규칙은 하나로 고정한다. `crc32` 필드를 0으로 둔 48바이트 header와
그 header가 가리키는 payload bytes 전체를 이어 붙여 계산한다.
`bootloader/common/image_format.h`에는 다음 검증을 반드시 둔다.

- `_Static_assert(sizeof(CsmosImgHeader) == 48, "...")`
- `_Static_assert(offsetof(CsmosImgHeader, kernel_size) == 40, "...")`
- `_Static_assert(offsetof(CsmosImgHeader, crc32) == 44, "...")`

Python image builder에는 pack/unpack round-trip 테스트와 CRC golden 테스트를
추가한다.

**BIOS disk I/O 경계(확정).** BIOS INT 13h와 INT 15h E820은 real mode BIOS
서비스이므로 protected-mode C stage2에서 직접 호출하지 않는다. 따라서 BIOS
경로의 디스크 읽기와 E820 수집은 protected mode 진입 전에 끝낸다.

- stage1 또는 새 `bootloader/bios/stage1_5.S` real-mode 단계가 INT 13h
  extended read로 payload header, stage2, kernel ELF를 모두 메모리에 읽는다.
- 같은 real-mode 단계가 INT 15h E820으로 memory map을 수집해 낮은 메모리의
  고정 버퍼에 저장한다.
- protected-mode stage2는 디스크를 다시 읽지 않는다. stage2는 이미 메모리에
  올라온 kernel ELF와 E820 buffer를 받아 ELF `PT_LOAD` 로더, Multiboot2 info
  합성, kernel jump만 수행한다.
- 임시 kernel buffer 주소는 `KERNEL_LOAD_BUFFER = 0x20000`로 유지한다.
  `stage2`가 이 주소에서 ELF를 읽는다는 계약을 `image_format.h`와 stage
  문서에 기록한다.

UEFI 경로에서는 FAT32 ESP가 선택이 아니라 **필수**다. 펌웨어는 ESP의
FAT32에서 `BOOTX64.EFI`를 읽어 부팅한다.

- **이미지 생성 도구는 mtools로 확정한다.** macOS의 `hdiutil`은 GPT
  내부 ESP 파티션만 독립적으로 만들 수 없고, `sgdisk`/`parted`는 macOS
  기본 설치가 아니다. mtools(`mformat`, `mcopy`)는 크로스 플랫폼이며
  Python `struct`로 만든 raw 이미지에 직접 FAT32를 포맷할 수 있다.
- `make install-deps`에 mtools를 추가한다.
  - macOS: `brew install mtools`
  - Linux: `apt-get install mtools dosfstools`
- 쓰기용 FAT32(설치기): 방법 1에서 CSMOS가 SSD의 ESP에 파일을 직접
  생성하려면 **최소 FAT32 writer를 커널 안에 구현**해야 한다. 이는
  난이도가 높은 별도 작업이므로 독립 항목으로 추적한다.
  - 회피책: 설치기가 파일 단위로 쓰지 않고, 미리 만들어 둔 ESP 이미지를
    block 단위로 통째로 기록하는 방식을 1차로 택할 수 있다. 이 경우
    커널 내 FAT32 writer 없이도 설치가 가능하다. 이 트레이드오프는
    방법 1 착수 전에 확정한다.

권장 GPT/UEFI layout (`csmos-live-uefi.img`):

- LBA 0: GPT protective MBR
- LBA 1: GPT primary header
- LBA 2–33: GPT partition entries (총 128 슬롯)
- Partition 1: EFI System Partition, FAT32, 약 64 MiB
  - GUID: `C12A7328-F81F-11D2-BA4B-00A0C93EC93B`
  - `/EFI/BOOT/BOOTX64.EFI`: CSMOS 자체 UEFI bootloader
  - `/EFI/CSMOS/csmos.elf`: kernel ELF
  - `/EFI/CSMOS/csmos.cfg`: boot config (옵션)
- Partition 2: CSMOS data partition, raw payload
  - GUID: 자체 정의 (예: `CCCCCCCC-0001-0000-0000-000000000001`)
  - 이 파티션의 LBA 0에 위 `CsmosImgHeader`를 둔다.
  - Phase A UEFI live boot는 kernel ELF를 ESP의 `\EFI\CSMOS\csmos.elf`에서
    읽는다. data partition은 live boot의 kernel load source가 아니라
    image UUID, boot source 판별, Phase B installer와 공통 검증을 위한
    metadata/payload 영역이다. UEFI loader가 이 파티션을 읽지 못해도 Phase A
    boot 자체가 막히면 안 된다.
  - Shell builtin만으로 시작하면 별도 userspace 파일은 없어도 된다.
- LBA 끝-33 … 끝-1: GPT secondary partition entries + secondary header

### 7. 자체 bootloader 확장

BIOS path:

- stage1은 512바이트 제약 때문에 최소 작업만 수행한다. A20 enable,
  boot drive 저장, `stage1_5` 또는 고정 크기 real-mode loader 읽기, 점프를
  담당한다.
- `stage1_5`(신규) 또는 확장 real-mode loader가 payload header
  (`CsmosImgHeader`, 6절)를 읽고 `kernel_lba`/`kernel_size`를 계산한다.
- real-mode loader가 INT 13h extended read로 stage2와 kernel ELF를 메모리에
  적재한다. protected-mode stage2에는 disk read abstraction을 두지 않는다.
- real-mode loader가 INT 15h E820을 호출해 memory map buffer를 만든 뒤
  stage2에 buffer 주소와 entry count를 넘긴다.
- stage2는 이미 적재된 kernel ELF를 `KERNEL_LOAD_BUFFER = 0x20000`에서 읽고
  `PT_LOAD` 로더로 최종 물리 주소에 재배치한다(6절).
- stage2가 Multiboot2 memory map을 real-mode loader가 수집한 E820 buffer
  기반으로 전달하도록 확장한다.
- 가능하면 VBE framebuffer 정보를 얻어 Multiboot2 framebuffer tag를 만든다.

UEFI path:

legacy BIOS가 없는 Intel 노트북을 위해 자체 UEFI bootloader를 추가한다.
Phase A의 결정 사항은 다음과 같이 모두 못 박는다.

- **빌드 체계: clang 단독으로 PE32+ EFI 애플리케이션을 직접 생성한다.**
  - 컴파일러: Homebrew LLVM의 clang(`-target x86_64-unknown-uefi`).
    이 트리플은 PE 서브시스템 0x000A(EFI Application)와 EFI용 DLL
    Characteristics를 자동 설정한다. `-target x86_64-unknown-windows`는
    서브시스템이 GUI(0x0002)로 잡혀 펌웨어가 로드를 거부하므로 사용하지
    않는다.
  - 링크: clang이 내부적으로 `lld-link`를 호출한다(`-fuse-ld=lld`).
    별도 링커 스크립트는 필요하지 않다.
  - 외부 의존 없음. gnu-efi, EDK2는 사용하지 않는다.
- **툴체인 설치(`make install-deps`에 추가):**
  - macOS: `brew install llvm mtools`
  - Linux: `apt-get install clang lld mtools dosfstools`
- **Makefile 변수(추가):**
  - `LLVM_PREFIX := $(shell brew --prefix llvm 2>/dev/null)`
  - macOS: `UEFI_CC := $(LLVM_PREFIX)/bin/clang`
  - Linux: `UEFI_CC := clang`
  - 공통: `UEFI_CFLAGS := -target x86_64-unknown-uefi -ffreestanding \
    -fno-stack-protector -mno-red-zone -mno-mmx -mno-sse -mno-sse2 \
    -fshort-wchar -Wall -Wextra -Ibootloader/uefi`
  - 공통: `UEFI_LDFLAGS := -target x86_64-unknown-uefi -fuse-ld=lld \
    -nostdlib -Wl,-entry:efi_main -Wl,-subsystem:efi_application`
- **EFI 헤더 출처: 자체 작성한 최소 헤더를 사용한다.** gnu-efi, EDK2
  헤더를 벤더링하지 않는다.
  - `bootloader/uefi/efi.h`를 직접 작성하고 필요한 최소 타입과 GUID만
    정의한다. UEFI 사양은 공개 표준으로 typedef 재정의는 라이선스 문제가
    없다.
  - 정의 대상(최소):
    - 정수 타입: `EFI_STATUS`, `EFI_HANDLE`, `EFI_GUID`, `EFI_PHYSICAL_ADDRESS`,
      `EFI_VIRTUAL_ADDRESS`, `UINTN`.
    - 매크로: `EFIERR(x)`, `EFI_SUCCESS`, `EFI_BUFFER_TOO_SMALL`,
      `EFI_LOAD_ERROR`, `IN`, `OUT`, `EFIAPI`(=`__attribute__((ms_abi))`).
    - 구조체: `EFI_TABLE_HEADER`, `EFI_SYSTEM_TABLE`, `EFI_BOOT_SERVICES`,
      `EFI_RUNTIME_SERVICES`, `EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL`,
      `EFI_LOADED_IMAGE_PROTOCOL`, `EFI_SIMPLE_FILE_SYSTEM_PROTOCOL`,
      `EFI_FILE_PROTOCOL`, `EFI_GRAPHICS_OUTPUT_PROTOCOL` 및 관련
      `EFI_GRAPHICS_OUTPUT_MODE_INFORMATION` / `EFI_PIXEL_BITMASK` /
      `EFI_GRAPHICS_PIXEL_FORMAT`, `EFI_MEMORY_DESCRIPTOR`,
      `EFI_DEVICE_PATH_PROTOCOL`.
    - GUID: `EFI_LOADED_IMAGE_PROTOCOL_GUID`,
      `EFI_SIMPLE_FILE_SYSTEM_PROTOCOL_GUID`,
      `EFI_GRAPHICS_OUTPUT_PROTOCOL_GUID`,
      `EFI_FILE_INFO_ID`.
  - 정의가 누락된 항목이 있으면 그 시점에 efi.h에 추가한다.
- **디렉터리 구조(확정):**
  - `bootloader/uefi/efi.h` — 위 최소 헤더
  - `bootloader/uefi/main.c` — `efi_main` 진입점
  - `bootloader/uefi/elf_loader.c` — ELF64 PT_LOAD 적재
  - `bootloader/uefi/mb2_handoff.c` — Multiboot2 info 합성 (3절 참고)
  - `bootloader/common/image_format.h` — 6절의 `CsmosImgHeader`
  - `kernel/src/arch/x86_64/uefi_entry.S` — UEFI 전용 64-bit kernel entry
    trampoline
- **UEFI loader 책임(순서 고정):**
  1. `SystemTable->ConOut`로 진행 로그 출력.
  2. `LocateProtocol(EFI_GRAPHICS_OUTPUT_PROTOCOL_GUID)`로 GOP 획득,
     원하는 모드(가능하면 1024×768 RGB) 설정.
  3. `LoadedImage->DeviceHandle → SimpleFileSystem → OpenVolume`으로
     ESP 루트를 열고 `\EFI\CSMOS\csmos.elf`를 메모리에 읽는다.
  4. ELF64 헤더 파싱, 각 `PT_LOAD` segment를 **`p_paddr` 기준 물리 주소에
     정확히 적재**한다.
     - 현재 kernel linker script는 `0x100000` 고정 물리 주소를 전제로 한다.
       relocatable/PIE 커널은 초기 구현에서 도입하지 않는다.
     - UEFI loader는 각 segment에 대해 `AllocatePages(AllocateAddress,
       EfiLoaderData, pages, &addr)`를 호출하고 `addr == ph->paddr`인지
       확인한다.
     - 할당 실패 또는 다른 주소 할당은 즉시 boot failure로 처리한다.
     - `p_memsz > p_filesz` 영역은 0으로 채운다.
  5. `GetMemoryMap`으로 메모리 맵 획득.
  6. **kernel handoff 포맷은 Multiboot2-compatible로 확정한다.**
     - 별도 `csmos_boot_info` 포맷은 도입하지 않는다.
     - UEFI loader는 메모리에 합성 Multiboot2 info 구조체를 만든다:
       framebuffer tag(type=8, 3절 명세), mmap tag(type=6, UEFI memory
       map을 E820 스타일로 변환), ACPI RSDP tag, end tag(type=0, size=8).
     - ACPI RSDP는 `EFI_SYSTEM_TABLE.ConfigurationTable`에서
       ACPI 2.0 GUID를 우선 탐색하고, 없으면 ACPI 1.0 GUID를 사용한다.
       RSDP revision >= 2이면 Multiboot2 ACPI new RSDP tag(type=15),
       그 외에는 old RSDP tag(type=14)로 전달한다. UEFI-only 노트북에서
       IOAPIC/ISO 파싱이 가능하려면 이 tag가 필수다.
     - UEFI loader는 `kernel_main`을 직접 호출하지 않는다. UEFI 애플리케이션
       쪽 함수 호출은 MS ABI이고, 커널은 SysV ABI와 커널 스택/초기 상태를
       전제로 하므로 직접 호출은 금지한다.
     - kernel에는 `kernel_entry64_from_uefi` assembly trampoline을 추가한다.
       UEFI loader는 ELF symbol table 또는 고정 exported symbol 주소로 이
       entry를 찾아 `mb2_info` 주소를 첫 번째 인자에 실어 점프한다.
     - `kernel_entry64_from_uefi` 책임:
       - interrupts disabled 상태 보장.
       - 커널 전용 stack 설정 및 16바이트 정렬.
       - SysV ABI로 `kernel_main(rdi=mb2_info)` 호출.
       - 필요한 경우 BIOS `_start64`와 같은 GDT/segment register 초기 상태
         설정.
       - BSS가 이미 ELF loader에 의해 0으로 초기화됐는지 검증.
       - UEFI firmware CR3를 그대로 쓰는 동안 `kernel_main` 초반 코드와
         kernel `PT_LOAD` 물리 범위가 identity-mapped 상태인지 확인.
     - framebuffer 물리 주소가 4GiB 위에 있을 수 있으므로, UEFI entry 또는
       early paging 단계는 GOP framebuffer 물리 범위를 커널 가상 주소 공간에
       매핑해야 한다. `framebuffer_range_is_mapped()`는 "4GiB identity map
       안에 있는가"가 아니라 "커널이 실제로 매핑했는가"를 기준으로 판단하도록
       수정한다.
  7. `ExitBootServices(image_handle, map_key)` — 실패 시 메모리 맵을
     재획득하고 재시도(최대 3회).
  8. `kernel_entry64_from_uefi(mb2_info)`로 점프.
- 화면 출력은 GOP framebuffer만으로 한다(VGA text mode 없음). 보완 항목
  D에 따라 GOP handoff 실패 대비 serial/POST 디버깅 수단을 갖춘다.
- Make target은 8절에 통합 정의한다.

### 8. 빌드와 검증 target

다음 Make target을 추가한다(각 target은 종속성, 선결조건, 자동 판정
방법까지 명시).

신규 빌드 target:

- `make shell-check`: Shell과 input 계층 build-only 검증. 성공 기준은
  `$(MAKE) build` 종료 코드 0.
- `make uefi-loader`: `bootloader/uefi/*.c`를 7절 변수로 컴파일해
  `build/boot/BOOTX64.EFI`를 생성한다.
- `make bios-live-img`: BIOS live 이미지 `csmos-bios.img`를 생성한다. 기존
  `make bios-img`는 이 target의 호환 alias로 유지한다.
- `make uefi-live-img`: 방법 2 UEFI live USB 이미지 `csmos-live-uefi.img`
  생성 (GPT + FAT32 ESP + CSMOS data partition). 호출:
  `python3 tools/mk_csmos_image.py --mode uefi-live --kernel
  build/csmos_kernel.elf --efi-loader build/boot/BOOTX64.EFI --out
  build/csmos-live-uefi.img --size 256M`.
- `make verify-uefi-live-img`: 생성된 UEFI 이미지의 구조를 자동 검증. 내용:
  - offset 0x1FE에서 `0x55AA` (protective MBR 시그니처)
  - offset 0x200(LBA 1)에서 `"EFI PART"` (GPT 시그니처)
  - ESP 파티션의 BPB(jump opcode + OEM name) 확인
  - data partition 선두에서 `"CSMOSIMG"` 매직 확인
  - 실패 시 exit 1.
- `make usb-writer`: macOS Swift USB 작성 GUI 앱 빌드 (아래 9절).

신규 실행/검증 target:

- `make run-bios-live-usb`: BIOS QEMU에서 `csmos-bios.img`를 부팅(상호작용용).
- `make run-bios-live-usb-check`: 같은 이미지를 자동 검증(serial socket 폴링). 성공
  기준은 30초 안에 serial socket 출력에 `csmos> ` 출현.
- `make run-uefi-live-usb`: OVMF QEMU에서 `csmos-live-uefi.img`를
  부팅(상호작용용). 호출:
  ```
  qemu-system-x86_64 $(QEMU_FLAGS) \
      -drive if=pflash,format=raw,readonly=on,file=$(OVMF_CODE) \
      -drive if=pflash,format=raw,file=$(OVMF_VARS) \
      -drive format=raw,file=build/csmos-live-uefi.img
  ```
  `OVMF_CODE`, `OVMF_VARS`는 기존 `make run-uefi`와 동일한 Darwin/Linux
  분기 로직을 따른다. `OVMF_VARS`는 첫 실행 시 템플릿에서 복사한다.
- `make run-uefi-live-usb-check`: 위 target의 자동 판정 버전.
- `make run-uefi-live-usb-xhci`: QEMU에 `-device qemu-xhci -device usb-kbd`를
  추가해 USB HID 키보드 경로를 검증한다(우선순위 9 참고). 자동 판정 시
  QMP 키 주입으로 `help\n`을 보내고 serial에서 `commands:` 응답을 확인한다.

명령행 dd 기반 보조 target:

- `make usb-live DEVICE=/dev/...`: `csmos-live-uefi.img`를 지정 디스크에
  dd로 굽는다. 기존 `make usb-bios`와 동일 패턴으로 구현하되 의존 target만
  `uefi-live-img`로 바꾼다. GUI(9절)가 기본 경로이며 이것은 CI/디버그용.

⚠ **이름 통일.** UEFI live USB 검증 target 이름은 `run-uefi-live-usb`
(및 `-check`) 하나로 통일한다. 문서·체크리스트의 다른 모든 곳도 이
이름만 사용한다. BIOS live USB 검증 target은 `run-bios-live-usb`
(및 `-check`)로 통일한다. `make run-uefi-img`와 `make run-live-usb`라는
모호한 이름은 사용하지 않는다.

(Phase B) installer target:

- `make installer-img`: USB installer image 생성.
- `make verify-installer-img`: installer manifest, ESP image, CSMOS data image
  checksum 검증.
- `make usb-installer DEVICE=/dev/...`: installer image를 USB에 기록. 기존
  `scripts/check-device.sh` safety prompt와 동일한 보호 장치를 사용한다.
- `make run-installer`: QEMU에서 installer USB + 빈 SSD image 부팅.
- `make run-installer-refuse-boot-source-check`: boot source 대상 설치 거부
  자동 검증.
- `make run-installer-too-small-check`: 너무 작은 SSD image 거부 자동 검증.
- `make run-installer-nvme-check`: NVMe SSD 설치 자동 검증.
- `make run-installer-ahci-check`: AHCI SSD 설치 자동 검증.
- `make run-installed`: 설치된 SSD image 단독 부팅.
- `make run-installed-uefi-check`: OVMF에서 설치된 SSD image 단독 부팅 자동 검증.
- `make run-installed-bios-check`: legacy BIOS에서 설치된 SSD image 단독 부팅
  자동 검증.

기존 target은 유지한다.

- `make bios-img` (`bios-live-img` alias)
- `make run-bios-img` (기존 호환 target, 새 문서에서는 `run-bios-live-usb` 사용)
- `make usb-bios`
- `make iso`
- `make usb`
- `make run-uefi` (Limine ISO + OVMF, optional 호환성 경로)

기존 Limine target은 optional compatibility/debug path로 유지하고,
active 구현 완료 판정은 자체 bootloader target 기준으로 한다.

### 9. USB 작성 GUI 도구 (macOS Swift)

명령행 `dd` 대신 사용자가 GUI로 USB를 굽는 macOS 앱을 제공한다. 방법 2의
최종 사용자 경험은 이 GUI로 완성된다.

#### 기술 선택 (확정)

- 언어/프레임워크: **Swift + SwiftUI** (macOS 13+ 타깃).
- 형태: 단일 `.app` 번들. 별도 런타임 설치 불필요.
- 위치: `tools/csmos-usb-writer/`.
- **프로젝트 형태는 Xcode 프로젝트(`.xcodeproj`)로 확정한다.** 이유:
  Swift Package(`swift build`)는 평탄한 CLI 바이너리만 생성하고 `.app`
  번들(`Contents/MacOS/`, `Info.plist`)을 만들지 않는다. `swift package
  generate-xcodeproj`는 Swift 5.9에서 제거되었다.
- 저장소에 포함되는 파일:
  - `tools/csmos-usb-writer/CSMOSUSBWriter.xcodeproj/`
  - `tools/csmos-usb-writer/CSMOSUSBWriter/App.swift` (`@main`)
  - `tools/csmos-usb-writer/CSMOSUSBWriter/DiskList.swift` (diskutil
    파싱)
  - `tools/csmos-usb-writer/CSMOSUSBWriter/Writer.swift` (권한 상승 dd
    호출)
  - `tools/csmos-usb-writer/CSMOSUSBWriter/Info.plist`
- 빌드 명령(`make usb-writer`가 래핑):
  ```
  xcodebuild \
      -project tools/csmos-usb-writer/CSMOSUSBWriter.xcodeproj \
      -scheme CSMOSUSBWriter -configuration Release \
      CONFIGURATION_BUILD_DIR=$(CURDIR)/build/usb-writer \
      build
  ```

#### 기능 요구사항

- live USB 이미지(`.img`) 선택. 기본값으로 `build/csmos-live-uefi.img`,
  보조 옵션으로 `build/csmos-bios.img` 경로를 제시한다.
- 연결된 **이동식(외장) 디스크만** 목록에 표시한다. 내장/시스템 디스크는
  목록에서 **제외한다**(비활성화가 아니라 보이지 않게 한다).
- 각 디스크의 model, 용량, `/dev/diskN`, 이동식 여부를 표시한다.
- **diskutil plist 파싱 규칙(확정).** `diskutil list -plist external` 로
  whole disk 후보를 받고, 각 후보에 대해 `diskutil info -plist
  /dev/diskN`을 파싱해 다음 키 조합을 적용한다.
  - `Internal == false` 필수. true면 차단.
  - `Ejectable == true` 필수.
  - `WholeDisk == true` 필수. APFS synthesized container 자체는 제외.
  - `Removable == true` **또는** `BusProtocol == "USB"` (SD 카드 리더와
    USB 모두 통과시키려면 둘 중 하나면 허용).
  - `Content == "Apple_APFS"`이고 `WholeDisk == false`인 항목은 제외.
  - 위 조건을 한 번이라도 실패하면 목록에서 제외한다.
- 굽기 전 확인 단계:
  - 대상 디스크 정보와 "이 디스크의 모든 데이터가 지워집니다" 경고 표시.
  - 명시적 확인(`ERASE`를 텍스트 필드에 정확히 입력)을 받아야만 진행한다.
- 굽기 실행:
  - 대상 디스크 unmount (`diskutil unmountDisk /dev/diskN`).
  - raw 디바이스(`/dev/rdiskN`)에 이미지 기록 (블록 크기 1m).
  - 1차 구현의 진행률은 indeterminate progress로 표시한다. `osascript`
    `do shell script`는 stdout을 SwiftUI에 안정적으로 스트리밍하지 못하므로
    바이트 단위 progress bar는 privileged helper/XPC 도입 뒤 후속 개선으로
    둔다.
  - 완료 후 eject (`diskutil eject /dev/diskN`).
- **권한 상승 경로(확정, 단일 경로).** raw 디스크 쓰기는 관리자 권한이
  필요하다.
  - 1차 구현은 **NSAppleScript + `osascript`의 `do shell script "..."
    with administrator privileges`** 패턴으로 한다.
    - SwiftUI 앱이 `NSAppleScript(source: "do shell script \"/bin/dd
      if=... of=/dev/rdiskN bs=1m status=progress\" with administrator
      privileges")`를 실행하면 macOS가 표준 관리자 비밀번호 대화상자를
      띄운다.
    - 한 번의 인증으로 다중 명령을 순차 실행하려면 `do shell script "sh
      -c 'A && B && C'" with administrator privileges` 형태로 묶는다.
    - shell 문자열 조립 전 image path와 disk path는 allowlist로 검증한다.
      disk path는 `/dev/diskN` 정규식만 허용하고 raw path는 내부에서
      `/dev/rdiskN`으로 변환한다. image path는 `FileManager`로 존재 여부와
      regular file 여부를 확인한 뒤 AppleScript quoted form 또는 동등한
      escaping helper를 통해서만 command string에 넣는다.
    - 권한 상승 직전에 `diskutil info -plist /dev/diskN`을 다시 실행해
      사용자가 고른 disk와 같은 whole external/ejectable disk인지 재검증한다.
    - 코드 서명·entitlements·helper bundle이 필요 없고 macOS 13+에서
      deprecated 경고가 없다.
  - `AuthorizationExecuteWithPrivileges`는 macOS 12 deprecated. `SMJobBless`
    /XPC privileged helper는 배포 단계에서 코드 서명과 함께 도입할 후속
    개선으로 둔다.
- 안전장치:
  - 위 plist 키 조합을 통과하지 못한 디스크는 UI에 표시되지 않는다.
  - 쓰기 후 read-back으로 헤더(매직 `CSMOSIMG` 등) 검증.
    - GPT 이미지의 경우 ESP 너머에 있는 data partition 선두에서 매직을
      확인한다.
    - BIOS 이미지의 경우 LBA 2048에서 매직을 확인한다.
    - read-back 검증은 대상 size, GPT primary header, data partition LBA,
      `CSMOSIMG` 매직을 모두 확인해야 통과한다.
- **CLI/headless 모드(자동 검증용).** GUI 바이너리는 다음 인자도 받는다.
  AGENT가 사람 개입 없이 동작을 검증하기 위해 필요하다.
  - `--list-disks-json`: 위 plist 필터를 적용한 후보 목록을 JSON으로
    표준 출력하고 종료. mock plist를 환경변수
    `CSMOS_DISKUTIL_MOCK_DIR`로 주입할 수 있다.
  - `--write --image <path> --device /dev/diskN --yes`: GUI 없이 동일
    쓰기 동작을 수행(권한 상승 대화는 동일).

#### 완료 기준

**AGENT 자동 판정(Phase A 완료 기준에 포함):**

- `make usb-writer`가 종료 코드 0으로 `.app` 번들을 생성한다.
- `tools/csmos-usb-writer/Tests/` 단위 테스트(`xcodebuild test`)가
  통과한다. 테스트 항목:
  - mock plist(내장 NVMe, USB 디스크, SD 카드, APFS synthesized 컨테이너)
    입력 시 위 필터 규칙이 외장 USB와 SD만 통과시키는지.
  - 매직 검증 함수가 `CSMOSIMG` 헤더를 가진 raw 바이트 스트림을 통과,
    아닌 것은 거부.
- `--list-disks-json` 모드로 mock plist 디렉터리를 주어 실행해 기대
  JSON과 일치.

**사람 수동 검증(Phase A 자동 완료 기준에는 포함하지 않음, 별도 체크리스트):**

- 앱에서 외장 USB를 선택해 live 이미지를 굽고, 그 USB가 QEMU
  `-drive format=raw`로 부팅되어 `csmos> `가 뜬다(루프백 검증).
- 내장 디스크가 대상 목록에 나타나지 않음을 사람이 시각적으로 확인한다.

## 방법 1: USB로 부팅해서 노트북 SSD에 설치 후 SSD 부팅 (Phase B)

방법 1은 Phase A 완료 뒤 이어서 구현하는 필수 후반부다. Phase A의 Shell,
UEFI loader, image builder, QEMU 검증 규약을 재사용하고, 여기에 스토리지
드라이버, block API, 설치기, SSD boot 검증을 추가한다.

Phase B의 1차 설치 전략은 **미리 생성한 ESP 이미지를 block 단위로 통째로
기록하는 방식**으로 확정한다. 커널 안에 FAT32 writer를 바로 구현하지 않는다.
설치기는 GPT를 만들고, ESP 파티션 영역에 prebuilt FAT32 ESP image를 그대로
쓴 뒤, CSMOS data partition에 payload header와 kernel metadata를 기록한다.
이렇게 하면 SSD 설치를 위해 필요한 커널 기능이 block read/write로 제한된다.

### 목표 흐름

1. 개발 머신에서 `make installer-img`로 설치 USB 이미지를 생성한다.
2. `make usb-installer DEVICE=/dev/diskX`로 USB에 쓴다.
3. Intel 노트북에 USB를 꽂고 Secure Boot를 끈 뒤 USB로 부팅한다.
4. CSMOS installer Shell이 뜬다.
5. Shell에서 `disk`로 SSD를 확인한다.
6. Shell에서 `install`을 실행한다.
7. 설치기가 대상 SSD를 다시 확인하고 destructive write 확인을 받는다.
8. SSD에 CSMOS bootloader, kernel image, metadata를 쓴다.
9. 설치 완료 후 `reboot`하거나 전원을 끈다.
10. USB를 제거하고 SSD로 부팅한다.
11. SSD에서 CSMOS kernel이 올라오고 `csmos> ` Shell이 뜬다.

### 방법 1 구현 단계

#### 1단계: QEMU 설치 시나리오 고정

- QEMU에서 두 개의 disk를 붙인다.
  - USB installer image
  - 빈 SSD 역할 raw image
- SSD 역할 disk는 NVMe를 기본으로 한다.
  - `-drive if=none,id=ssd,file=build/qemu-ssd.img,format=raw`
  - `-device nvme,drive=ssd,serial=CSMOSSSD0`
  - AHCI는 fallback 검증으로 별도 target을 둔다.
- `make run-installer`는 USB를 boot disk로, 빈 SSD를 install target으로 붙인다.
- `make run-installed`는 설치 후 SSD image만 boot disk로 붙인다.
- 성공 기준:
  - installer Shell이 뜬다.
  - `disk` 명령이 USB와 SSD를 구분해서 출력한다.
  - `install --target boot-source` 또는 동등한 boot source 대상 설치 시도가
    hard fail 한다.
  - `install` 후 SSD image 단독 부팅이 된다.

#### 2단계: Phase B 공통 선결 API

- PCI 공통 계층은 4절 요구사항을 모두 만족해야 한다.
- DMA/MMIO API는 5절 요구사항을 모두 만족해야 한다.
- block API는 `BlockDevice` 구조와 `is_boot_source` 불변 플래그를 제공해야 한다.
- 완료 기준:
  - `make build`
  - QEMU에서 `pci` 명령이 NVMe controller와 xHCI controller를 출력
  - `disk` 명령이 USB boot source와 빈 NVMe SSD를 서로 다른 block device로 출력

#### 3단계: NVMe driver (우선 경로)

- NVMe는 Intel 노트북 SSD의 기본 예상 경로다.
- 구현 항목:
  - MMIO BAR 매핑
  - bus mastering enable
  - controller reset/enable
  - admin queue와 IO queue를 DMA-safe contiguous memory에 배치
  - PRP list 구성
  - identify controller/namespace
  - polling completion path
  - read/write/flush
  - timeout, controller reset, command failure reporting
- 완료 기준:
  - `make run-installer-nvme-check`
  - `disk` 명령이 NVMe namespace model/size/block size 출력
  - test write/read-back이 임시 LBA에서 성공

#### 4단계: AHCI driver (호환 경로)

- AHCI는 SATA SSD 또는 QEMU fallback용이다.
- 구현 항목:
  - ABAR MMIO 매핑
  - port discovery
  - command list/FIS/PRDT DMA buffer 할당
  - IDENTIFY DEVICE
  - read/write DMA EXT
  - polling completion과 timeout/error reset
- 완료 기준:
  - `make run-installer-ahci-check`
  - `disk` 명령이 AHCI disk를 출력
  - test write/read-back이 임시 LBA에서 성공

#### 5단계: installer image format

- installer USB에는 다음 payload를 포함한다.
  - 자체 UEFI bootloader `BOOTX64.EFI`
  - CSMOS kernel ELF
  - install manifest
  - SSD에 block-copy 할 prebuilt ESP image
  - CSMOS data partition payload
- install manifest 필드:
  - magic/version
  - image UUID
  - source image offset/size
  - target layout type (`uefi-gpt-v1`)
  - minimum disk size
  - ESP image offset/size/checksum
  - CSMOS data image offset/size/checksum
- installer image와 live image는 같은 boot code를 공유하되 boot config flag로
  모드를 구분한다.
  - installer mode: Shell에서 `install` 명령 활성화
  - live mode: USB root를 유지하고 `install`은 read-only 안내만 출력

#### 6단계: 대상 SSD 선택과 보호 장치

- block device 목록에 boot source 여부를 표시한다.
- boot source 판별 규칙:
  - UEFI: `LoadedImage->DeviceHandle`에서 얻은 device path, ESP GPT disk GUID,
    CSMOS image UUID를 kernel boot info에 기록한다.
  - BIOS: BIOS boot drive number와 CSMOS image UUID를 kernel boot info에 기록한다.
  - block layer는 이 정보를 바탕으로 `is_boot_source`를 immutable로 설정한다.
- `install`은 `is_boot_source == true`인 대상에 대한 write를 hard fail 한다.
- 대상 후보:
  - NVMe namespace
  - AHCI SATA disk
- 설치 전 확인:
  - 대상 disk model/size/controller 출력
  - `type YES to erase` 같은 명시 확인
  - 너무 작은 disk 거부
  - boot source와 같은 device 거부
- 실패 시 어떤 LBA까지 썼는지 로그를 남긴다.
- QEMU 자동 검증:
  - boot source USB에 설치 시도 → exit code 1, `refusing to install to boot source`
    로그 확인
  - 너무 작은 SSD image → exit code 1, `target too small` 로그 확인

#### 7단계: SSD write 구현

UEFI 설치:

- GPT 생성
- EFI System Partition 생성
- prebuilt FAT32 ESP image를 ESP 파티션 영역에 block-copy
- CSMOS data partition 생성
- data partition에 `CsmosImgHeader`, kernel metadata, installer manifest copy 기록
- 설치 후 block read-back으로 GPT header, ESP BPB, `/EFI/BOOT/BOOTX64.EFI`
  존재 여부, data partition `CSMOSIMG` 매직, checksum을 검증
- UEFI NVRAM boot entry 등록은 초기 범위에서 생략 가능하다.
  - fallback path `/EFI/BOOT/BOOTX64.EFI`를 사용한다.

Intel 노트북 성공률을 위해 UEFI 설치를 최종 필수 경로로 잡는다.
legacy BIOS/CSM은 호환성 경로로 유지한다.

BIOS/legacy 설치(호환 경로):

- SSD LBA 0에 CSMOS BIOS stage1 또는 protective MBR + boot code를 쓴다.
- reserved area에 real-mode loader/stage2를 쓴다.
- payload area에 kernel ELF와 payload header를 쓴다.
- 설치 후 block read-back으로 header와 checksum을 검증한다.

#### 8단계: SSD 부팅 검증

- QEMU BIOS:
  - 설치된 SSD raw image를 `-drive format=raw,file=...`로 단독 부팅
  - Shell prompt 확인
- QEMU UEFI:
  - OVMF로 설치된 SSD image 단독 부팅
  - GOP framebuffer 출력 확인(VGA fallback 없음)
  - Shell prompt 확인
- 실제 Intel 노트북:
  - Secure Boot disabled
  - USB installer boot
  - SSD 설치
  - USB 제거
  - SSD boot
  - Shell prompt 확인

### 방법 1 완료 기준

- `make installer-img`가 deterministic하게 성공한다.
- `make run-installer`에서 QEMU 설치가 가능하다.
- `make run-installed`에서 설치된 SSD image가 Shell까지 부팅한다.
- `make run-installer-refuse-boot-source-check`가 boot source 대상 설치를
  거부한다.
- `make run-installer-nvme-check`가 NVMe SSD 설치와 read-back 검증을 통과한다.
- `make run-installed-uefi-check`가 설치된 SSD image를 OVMF로 단독 부팅해
  `csmos> `를 출력한다.
- 실제 Intel 노트북에서 USB 설치 후 SSD 단독 부팅으로 Shell prompt가 뜬다.
- 설치 관련 결정 변경 사항이 `docs/PROJECT_MEMORY.md`, `README.md`,
  `CSMOS.md`, `docs/booting-real-hardware.md`에 반영되어 있다.

## 방법 2: USB 자체로 부팅해서 Shell까지 진입

### 목표 흐름

1. 개발 머신에서 `make uefi-live-img`로 UEFI live USB 이미지를 생성한다.
2. `make usb-live DEVICE=/dev/diskX`로 USB에 쓴다.
3. Intel 노트북에 USB를 꽂고 Secure Boot를 끈 뒤 USB를 boot device로 선택한다.
4. CSMOS kernel이 USB에서 직접 부팅한다.
5. 화면에 kernel log가 출력된다.
6. keyboard 또는 serial input으로 `csmos> ` Shell을 조작한다.

### 방법 2 구현 단계

#### 1단계: live USB image format

- live USB image는 installer image와 같은 bootloader/image builder를 사용한다.
- boot config flag는 `live`로 둔다.
- USB의 payload area에 kernel ELF를 포함한다.
- Shell builtin만으로 시작한다면 별도 root filesystem은 필수가 아니다.
- 이후 파일 기반 명령이 필요하면 CSMOS partition 또는 FAT32 partition을
  추가한다.

#### 2단계: 자체 BIOS live boot

- 기존 `csmos-bios.img`를 확장해 payload header(`CsmosImgHeader`) 기반으로
  부팅한다. UEFI 이미지(`csmos-live-uefi.img`)와는 별도 산출물이다(6절).
- 고정 `STAGE2_SECTORS`, `BOOT_TOTAL_SECTORS` 의존성을 줄인다.
- `make run-bios-live-usb-check`(BIOS)에서 QEMU BIOS 부팅으로 Shell까지
  자동 검증한다.
- legacy BIOS/CSM이 있는 노트북에서는 이 경로로 USB 부팅한다.

#### 3단계: 자체 UEFI live boot

- Intel 노트북 UEFI-only 가능성을 위해 `BOOTX64.EFI` 자체 loader를 제공한다.
- `make uefi-live-img`는 6절 layout의 GPT + FAT32 ESP + CSMOS data
  partition을 생성한다. 도구는 mtools(`mformat`, `mcopy`)와 Python
  `struct` 직접 작성으로 확정한다.
- UEFI loader는 ESP의 `\EFI\CSMOS\csmos.elf`를 읽고 7절 절차대로 Multiboot2
  -compatible info를 합성한 뒤 `kernel_entry64_from_uefi` trampoline으로
  점프한다. `kernel_main` 직접 호출은 금지한다.
- `make run-uefi-live-usb-check`에서 OVMF로 Shell까지 자동 검증한다.

#### 4단계: Shell 입력 검증

- QEMU serial (자동 판정):
  - `help`, `clear`, `mem`, `uptime`, `reboot`, `halt` 검증.
  - `disk` 명령은 Phase B block API 항목이므로 Phase A 검증에서 제외한다.
- QEMU PS/2 keyboard (자동 판정):
  - `make run-bios-live-usb-check`가 30초 안에 prompt 도달을 확인하고,
    이어서 `tools/qemu-verify.py`가 QMP 키 주입 스크립트로
    `help\n`을 보내 응답 문자열 `commands:`를 확인한다.
- QEMU xHCI USB keyboard (자동 판정):
  - `make run-uefi-live-usb-xhci` 통과를 우선순위 9 전제로 둔다.
- 실제 노트북 (사람 수동 검증, AGENT 완료 기준 외):
  - 내장 keyboard가 동작하는지 확인.
  - 동작하지 않으면 우선순위 9의 xHCI USB HID 경로로 분기. 이 분기는
    `run-uefi-live-usb-xhci`가 QEMU에서 통과한 상태에서만 진행한다.

#### 5단계: USB boot source 인식

- kernel boot info에 boot source를 기록한다.
  - BIOS: boot drive number, image header LBA
  - UEFI: loaded image device path 또는 ESP GUID
- Shell `disk` 명령은 boot source USB를 표시한다.
- 방법 2에서는 USB 자체를 root/boot source로 유지한다.

### 방법 2 완료 기준

**AGENT 완료 기준(1-shot 자동 판정 대상).** 아래 모두가 통과해야 방법 2
구현이 종료된 것으로 간주한다.

- `make bootloader`가 종료 코드 0(stage1 버그 수정 후).
- `make bios-live-img`, `make uefi-live-img`가 deterministic하게 성공한다.
  - deterministic 판정은 전체 이미지 SHA-256이 아니라 정규화된 구조 검증
    기준이다. GPT disk GUID, partition GUID, FAT volume serial, FAT 파일
    timestamp는 image builder에서 고정값으로 설정한다. 그래도 mtools가
    timestamp를 흔드는 환경이면 SHA 비교 대신 `verify-uefi-live-img`의
    구조 검증을 통과 기준으로 삼는다.
- `make verify-uefi-live-img`가 GPT/FAT32 ESP/payload header 구조를 통과.
- `make run-bios-live-usb-check`가 30초 내 serial socket에 `csmos> ` 출력.
- `make run-uefi-live-usb-check`가 30초 내 serial socket 출력에 `csmos> ` 출력.
- `make run-uefi-live-usb-xhci`가 QMP 키 주입 `help\n` 후 serial 출력에서
  `commands:` 응답 확인.
- `make usb-writer`가 `.app` 번들을 빌드.
- `xcodebuild test`(usb-writer 단위 테스트) 통과.

**사람 수동 검증(AGENT 범위 외).** 아래 항목은 자동화가 원천적으로
불가능하므로 별도 체크리스트로 분리해 사람이 수행한다.

- GUI 앱으로 외장 USB를 굽고, 그 USB를 QEMU `-drive format=raw`로 부팅해
  `csmos> ` 도달(루프백 검증).
- GUI에서 내장 디스크가 대상 목록에 보이지 않음을 시각적으로 확인.
- 실제 Intel 노트북에서 USB 부팅 후 `csmos> ` Shell prompt가 뜸.
- 노트북 내장/외장 키보드로 Shell 명령을 실행 가능.

## 구현 우선순위

각 항목 뒤의 `[규모]`는 상대적 작업량 감각이다(S/M/L/XL). AGENT는 Phase A를
완료한 뒤 Phase B로 넘어간다. 각 단계는 선결조건이 충족된 상태에서만
착수하고, 완료 기준이 통과한 뒤에만 다음 단계로 넘어간다.

### Phase A: 방법 2 live USB Shell 부팅

0. **(완료된 선결 확인)** `bootloader/bios/stage1.S` read loop가
   `.read_done`으로 분기하는지 확인한다. `[S]`
   - 선결: 없음.
   - 완료 기준: `rg 'jz \\.done' bootloader/bios/stage1.S`가 결과를 내지
     않고, `rg 'jz \\.read_done' bootloader/bios/stage1.S`가 결과를 낸다.
     이후 `make bootloader`는 1번 host tooling 단계에서 objcopy 준비 후
     검증한다.

1. host tooling과 검증 target 골격을 추가한다. `[M]`
   - 선결: 0번 통과.
   - 구현 항목: `require-qemu`, `require-mtools`, `require-uefi-toolchain`,
     `require-xcodebuild`, `tools/qemu-verify.py`.
   - 완료 기준: 각 require target이 도구 부재 시 명확한 오류 메시지로
     실패하고, 도구 존재 시 종료 코드 0.

2. Shell skeleton과 serial polling input을 먼저 구현한다. `[M]`
   - 선결: 1번 통과.
   - 이유: COM1 polling Shell은 IRQ/IOAPIC 없이 검증 가능하므로 입력 계층의
     첫 smoke test로 둔다.
   - 완료 기준: `make run-bios-live-usb-check`가 30초 안에 `csmos> `를
     확인하고, serial socket으로 `help\n` 주입 후 `commands:`를 확인.

3. console abstraction을 정리한다. `[M]`
   - 선결: 2번 통과.
   - 구현 항목: `console_ops { putc, write, clear, backspace, cursor }`,
     VGA/framebuffer backend, `kprint` 경로 연결.
   - 완료 기준: `clear`, Backspace, prompt 재출력이 VGA/framebuffer/serial에서
     레이아웃 깨짐 없이 동작.

4. IDT callback 등록, IRQ 공용 stub, PIC masking, IOAPIC routing을 구현한다. `[M]`
   - 선결: 3번 통과.
   - 구현 항목:
     1. `idt_register_handler(vector, callback)` 또는 IRQ 32-47 callback table.
     2. `isr.S`에 IRQ 공용 stub 추가.
     3. `acpi_find_ioapic()`, `acpi_find_iso()` 추가.
     4. legacy 8259를 vector 0x20-0x2F로 remap 후 전체 마스킹.
     5. IOAPIC redirection entry를 보완 B 규칙에 따라 설정.
   - 완료 기준: `make build` 통과, timer tick 카운터가 30초 안에 10 이상
     증가함을 serial 출력으로 확인.

5. PS/2 keyboard driver를 구현한다. `[M]`
   - 선결: 4번 통과.
   - 구현 순서: IRQ 33 handler 등록 -> set 2 초기화 시퀀스 -> IOAPIC IRQ1
     mask bit 해제.
   - 완료 기준: QMP key injection으로 `help\n` 입력 후 serial 출력에서
     `commands:` 확인.

6. DMA/MMIO 공통 메모리 API를 구현한다. `[M]`
   - 선결: 2번 통과.
   - 구현 항목: `dma_alloc_contiguous`, `dma_free_contiguous`,
     `mmio_map_uncached`, cache/ordering 주의사항 문서화.
   - 이유: xHCI ring/control transfer와 Phase B NVMe/AHCI가 모두 DMA-safe
     contiguous memory와 uncached MMIO mapping을 필요로 한다.
   - 완료 기준: `make build`, DMA allocation alignment/unit test, QEMU MMIO
     mapping smoke test 통과.

7. PCI 공통 계층을 구현한다. `[M]`
   - 선결: 2번 통과.
   - 구현 항목: config I/O, 32/64-bit BAR, capability walk, bus mastering,
     MMIO uncached mapping.
   - 완료 기준: `pci\n` 명령 주입 후 `0000:00:`로 시작하는 장치가 1개 이상
     출력되고, QEMU xHCI 장치가 class `0x0c/0x03/0x30`으로 보인다.

8. payload header 기반 image builder와 live image target을 구현한다. `[M]`
   - 선결: 6절 `CsmosImgHeader` 정의와 static assert 반영.
   - 완료 기준: `make bios-live-img`, `make uefi-live-img`,
     `make verify-uefi-live-img` 통과.

9. 자체 UEFI bootloader와 kernel UEFI entry trampoline을 구현한다. `[XL]`
   - 선결: 1번, 8번 통과.
   - 구현 항목: `BOOTX64.EFI`, GOP framebuffer handoff, `AllocateAddress`
     기반 `p_paddr` 적재, `kernel_entry64_from_uefi`, framebuffer 물리 범위
     매핑.
   - 완료 기준: `make uefi-loader` 종료 코드 0, `BOOTX64.EFI`가 PE32+
     EFI Application subsystem 0x000A, `make run-uefi-live-usb-check` 통과.

10. xHCI USB HID keyboard를 구현한다. `[XL]`
   - 선결: 6번, 7번, 9번 통과.
   - 구현 항목: xHCI controller discovery, MMIO/DMA rings, control transfer,
     interrupt endpoint polling, HID boot keyboard report 처리.
   - 완료 기준: `make run-uefi-live-usb-xhci`가 QMP key injection으로
     `help\n` 입력 후 `commands:` 응답 확인.

11. macOS Swift USB 작성 GUI 앱을 구현한다. `[L]`
   - 선결: 8번 통과.
   - 완료 기준: `make usb-writer`, `xcodebuild test`, `--list-disks-json`
     mock 테스트 통과.

### Phase B: 방법 1 USB installer에서 SSD 설치 후 SSD 부팅

12. Phase B block API skeleton을 구현한다. `[M]`
   - 선결: Phase A 6번, 7번 통과.
   - 구현 항목: `BlockDevice`, read/write/flush 함수 포인터, immutable
     `is_boot_source`, block registry.
   - 완료 기준: `make build`, `disk` 명령이 boot source와 test block device를
     구분해 출력.

13. NVMe block driver를 구현한다. `[XL]`
   - 선결: 12번 통과.
   - 완료 기준: `make run-installer-nvme-check`에서 NVMe namespace 감지,
     identify 출력, 임시 LBA write/read-back 성공.

14. AHCI block driver를 구현한다. `[L]`
   - 선결: 12번 통과.
   - 완료 기준: `make run-installer-ahci-check`에서 AHCI disk 감지,
     identify 출력, 임시 LBA write/read-back 성공.

15. installer image와 manifest를 구현한다. `[M]`
   - 선결: 8번, 13번 통과.
   - 구현 항목: `make installer-img`, prebuilt ESP image, CSMOS data image,
     install manifest checksum.
   - 완료 기준: `make installer-img`, `make verify-installer-img` 통과.

16. `install` Shell 명령과 설치 안전장치를 구현한다. `[L]`
   - 선결: 13번, 15번 통과.
   - 구현 항목: target selection, `is_boot_source` hard fail, size check,
     `type YES to erase`, failure LBA logging.
   - 완료 기준: `make run-installer-refuse-boot-source-check`,
     `make run-installer-too-small-check` 통과.

17. SSD write path를 구현한다. `[L]`
   - 선결: 16번 통과.
   - 구현 항목: GPT write, ESP image block-copy, CSMOS data partition write,
     read-back checksum.
   - 완료 기준: `make run-installer-nvme-check`에서 설치 완료 로그와 read-back
     검증 통과.

18. 설치된 SSD 단독 부팅을 검증한다. `[M]`
   - 선결: 17번 통과.
   - 완료 기준: `make run-installed-uefi-check`가 OVMF에서 SSD image만으로
     `csmos> `를 출력. `make run-installed-bios-check`는 legacy 호환 경로로
     별도 통과.

19. 문서와 프로젝트 메모리를 갱신한다. `[S]`
   - 선결: 18번 통과.
   - 완료 기준: `docs/PROJECT_MEMORY.md`, `README.md`, `CSMOS.md`,
     `docs/booting-real-hardware.md`, `TODO.md`가 새 target 이름과 Phase A/B
     상태를 반영한다.

실물 노트북 검증은 자동화가 불가능하므로 Phase A/B 자동 완료 뒤 사람이
수행한다. 실물 결과는 반드시 `docs/PROJECT_MEMORY.md`에 기록한다.

## 권장 파일 추가 위치

- `kernel/include/smos/shell/shell.h`
- `kernel/src/shell/shell.c`
- `kernel/include/smos/console/console.h`
- `kernel/src/console/console.c`
- `kernel/include/smos/drivers/keyboard.h`
- `kernel/src/drivers/keyboard/ps2_keyboard.c`
- `kernel/include/smos/drivers/xhci.h`
- `kernel/src/drivers/xhci/xhci.c`
- `kernel/src/drivers/xhci/usb_hid_keyboard.c`
- `kernel/include/smos/drivers/pci.h`
- `kernel/src/drivers/pci/pci.c`
- `kernel/include/smos/memory/dma.h`
- `kernel/src/memory/dma.c`
- `kernel/include/smos/memory/mmio.h`
- `kernel/src/memory/mmio.c`
- `kernel/src/arch/x86_64/ioapic.c`, `kernel/include/smos/arch/x86_64/ioapic.h`
- `kernel/src/arch/x86_64/uefi_entry.S`
- `bootloader/common/image_format.h` (6절 `CsmosImgHeader`)
- `bootloader/uefi/efi.h` (7절 최소 EFI 헤더)
- `bootloader/uefi/main.c` (`efi_main`)
- `bootloader/uefi/elf_loader.c`
- `bootloader/uefi/mb2_handoff.c`
- `tools/mk_csmos_image.py`
- `tools/qemu-verify.py` (QEMU 자동 검증 진입점)
- `tools/csmos-usb-writer/` (Swift GUI USB 작성 앱, **Xcode 프로젝트 확정**)
  - `tools/csmos-usb-writer/CSMOSUSBWriter.xcodeproj/`
  - `tools/csmos-usb-writer/CSMOSUSBWriter/App.swift`
  - `tools/csmos-usb-writer/CSMOSUSBWriter/DiskList.swift` (diskutil 파싱)
  - `tools/csmos-usb-writer/CSMOSUSBWriter/Writer.swift` (osascript 권한
    상승 dd 호출)
  - `tools/csmos-usb-writer/CSMOSUSBWriter/Info.plist`
  - `tools/csmos-usb-writer/Tests/` (단위 테스트, mock plist 포함)

Phase B 전용 파일은 Phase B에서 추가한다.

- `kernel/include/smos/drivers/block.h`, `kernel/src/drivers/block/block.c`
- `kernel/include/smos/drivers/nvme.h`, `kernel/src/drivers/nvme/nvme.c`
- `kernel/include/smos/drivers/ahci.h`, `kernel/src/drivers/ahci/ahci.c`
- `kernel/include/smos/install/installer.h`, `kernel/src/install/installer.c`
- `tools/mk_csmos_installer.py`

## 검증 체크리스트

**Phase A 방법 2 AGENT 자동 검증(모두 종료 코드 0이어야 함):**

- `make check`
- `make build`
- `make bootloader` (stage1 버그 수정 후)
- `make bios-live-img`
- `make run-bios-live-usb-check`
- `make uefi-live-img`
- `make verify-uefi-live-img`
- `make uefi-loader`
- `make run-uefi-live-usb-check`
- `make run-uefi-live-usb-xhci`
- `make usb-writer` (Swift GUI 앱 빌드)
- `xcodebuild test`로 usb-writer 단위 테스트
- usb-writer `--list-disks-json`이 mock plist에서 기대 JSON 반환

**Phase A 방법 2 사람 수동 검증(AGENT 범위 외, 사람이 별도 수행):**

- GUI로 외장 USB 굽기 → 그 USB를 QEMU `-drive format=raw`로 루프백 부팅
  하면 `csmos> ` 도달.
- GUI에서 내장 디스크가 대상 목록에 없는 것을 시각적으로 확인.
- 실제 노트북 테스트 전 Secure Boot disabled 확인.
- 실제 노트북 부팅 결과를 `docs/PROJECT_MEMORY.md`에 기록.

**Phase B 방법 1 AGENT 자동 검증(모두 종료 코드 0이어야 함):**

- `make installer-img`
- `make run-installer`
- `make run-installer-refuse-boot-source-check`
- `make run-installer-nvme-check`
- `make run-installer-ahci-check`
- `make run-installed`
- `make run-installed-uefi-check`

## 주요 리스크와 대응

- Intel 노트북이 UEFI-only일 수 있다.
  - 대응: 자체 UEFI bootloader를 필수 구현으로 둔다.
- 내장 키보드가 PS/2로 노출되지 않을 수 있다.
  - 대응: serial shell로 초기 검증 후 USB HID/xHCI keyboard를 구현한다.
    이는 방법 2 실물 검증의 가장 큰 변수다.
- custom BIOS loader는 framebuffer를 제공하지 않는다.
  - 대응: VGA text를 기본으로 유지하고, UEFI GOP framebuffer handoff를
    별도 구현한다.
- raw 고정 섹터 레이아웃은 커널 크기 증가에 취약하다.
  - 대응: payload header와 image builder를 도입한다.
- Swift GUI의 raw 디스크 쓰기는 관리자 권한이 필요하다.
  - 대응(확정): `NSAppleScript`로 `osascript`의 `do shell script ...
    with administrator privileges` 패턴으로 `dd`를 호출한다(9절). 코드
    서명·entitlements·helper bundle 의존을 모두 피한다.
- GUI가 잘못된 디스크를 대상으로 삼으면 데이터가 파괴된다.
  - 대응: 이동식 디스크만 노출, 내장/부팅 디스크 차단, 명시 확인,
    쓰기 후 read-back 검증.

- SSD 설치는 destructive operation이다.
  - 대응: boot source hard fail, 명시 확인, 너무 작은 disk 거부, read-back
    checksum, QEMU 거부 테스트를 필수로 둔다.
