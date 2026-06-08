/* CSMOS BIOS stage 1.
 *
 * Runs at 0000:7c00, reads a fixed raw payload from LBA 1 to 0x10000,
 * enables protected mode, and jumps to stage2 at 0x10000.
 */

.intel_syntax noprefix
.code16
.section .text
.global _start

#ifndef BOOT_TOTAL_SECTORS
#define BOOT_TOTAL_SECTORS 768
#endif

.set STAGE2_SEGMENT, 0x1000
.set SECTORS_PER_CHUNK, 32

_start:
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7c00
    sti

    mov [boot_drive], dl

    call enable_a20
    call read_payload

    cli
    lgdt [gdt_descriptor]

    mov eax, cr0
    or eax, 1
    mov cr0, eax

    .byte 0x66, 0xea
    .long protected_mode
    .word 0x08

enable_a20:
    in al, 0x92
    or al, 0x02
    and al, 0xfe
    out 0x92, al
    ret

read_payload:
    mov word ptr [remaining], BOOT_TOTAL_SECTORS
    mov word ptr [dest_segment], STAGE2_SEGMENT
    mov dword ptr [next_lba], 1
    mov dword ptr [next_lba + 4], 0

.read_loop:
    mov ax, [remaining]
    test ax, ax
    jz .read_done

    cmp ax, SECTORS_PER_CHUNK
    jbe .use_remaining
    mov ax, SECTORS_PER_CHUNK
.use_remaining:
    mov [dap_count], ax

    mov ax, [dest_segment]
    mov [dap_segment], ax
    mov word ptr [dap_offset], 0

    mov eax, [next_lba]
    mov [dap_lba], eax
    mov eax, [next_lba + 4]
    mov [dap_lba + 4], eax

    mov si, offset dap
    mov dl, [boot_drive]
    mov ah, 0x42
    int 0x13
    jc disk_error

    mov ax, [dap_count]
    sub [remaining], ax

    mov bx, ax
    shl bx, 5
    add [dest_segment], bx

    movzx eax, word ptr [dap_count]
    add [next_lba], eax
    adc dword ptr [next_lba + 4], 0
    jmp .read_loop

.read_done:
    ret

disk_error:
    mov si, offset disk_error_msg
    call print_string
.halt:
    hlt
    jmp .halt

print_string:
    lodsb
    test al, al
    jz .print_done
    mov ah, 0x0e
    mov bx, 0x0007
    int 0x10
    jmp print_string
.print_done:
    ret

.align 8
gdt:
    .quad 0x0000000000000000
    .quad 0x00cf9a000000ffff
    .quad 0x00cf92000000ffff
gdt_end:

gdt_descriptor:
    .word gdt_end - gdt - 1
    .long gdt

.align 4
dap:
    .byte 0x10
    .byte 0
dap_count:
    .word 0
dap_offset:
    .word 0
dap_segment:
    .word 0
dap_lba:
    .quad 0

boot_drive:
    .byte 0
remaining:
    .word 0
dest_segment:
    .word 0
next_lba:
    .quad 0

disk_error_msg:
    .asciz "CSMOS disk read error"

.code32
protected_mode:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, 0x90000
    mov eax, 0x10000
    jmp eax

.org 510
    .word 0xaa55
