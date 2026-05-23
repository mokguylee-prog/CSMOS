.intel_syntax noprefix
.code32
.section .text.entry, "ax"
.global stage2_entry

stage2_entry:
    mov esp, 0x90000
    call bootloader_main

.halt:
    hlt
    jmp .halt
