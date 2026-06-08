/* CSMOS boot stub: Multiboot2 header + 32-bit to 64-bit long mode transition. */

.set MB2_MAGIC,  0xE85250D6
.set EFER_MSR,   0xC0000080

.section .text.boot, "ax"
.code32
.align 8
mb2_hdr_start:
    .long   MB2_MAGIC
    .long   0
    .long   (mb2_hdr_end - mb2_hdr_start)
    .long   -(MB2_MAGIC + (mb2_hdr_end - mb2_hdr_start))
    .short  5
    .short  0
    .long   20
    .long   1024
    .long   768
    .long   32
    .align  8
    .short  0
    .short  0
    .long   8
mb2_hdr_end:

.global _start
.type   _start, @function
_start:
    cli

    cmpl    $0x36D76289, %eax
    je      .L_mb2_ok
.L_mb2_err:
    hlt
    jmp     .L_mb2_err
.L_mb2_ok:

    movl    %ebx, mbi_phys

    movl    $(boot_pdpt + 3), boot_pml4
    movl    $0, boot_pml4 + 4

    movl    $(boot_pd0 + 3), boot_pdpt
    movl    $0, boot_pdpt + 4
    movl    $(boot_pd1 + 3), boot_pdpt + 8
    movl    $0, boot_pdpt + 12
    movl    $(boot_pd2 + 3), boot_pdpt + 16
    movl    $0, boot_pdpt + 20
    movl    $(boot_pd3 + 3), boot_pdpt + 24
    movl    $0, boot_pdpt + 28

    movl    $boot_pd0, %edi
    movl    $0x83, %eax
    movl    $2048, %ecx
.L_fill:
    movl    %eax, (%edi)
    movl    $0,   4(%edi)
    addl    $0x200000, %eax
    addl    $8, %edi
    loop    .L_fill

    movl    %cr4, %eax
    orl     $0x20, %eax
    movl    %eax, %cr4

    movl    $boot_pml4, %eax
    movl    %eax, %cr3

    movl    $EFER_MSR, %ecx
    rdmsr
    orl     $0x900, %eax              /* LME + NXE */
    wrmsr

    movl    %cr0, %eax
    orl     $0x80000001, %eax
    movl    %eax, %cr0

    lgdtl   (boot_gdtr)
    ljmpl   $0x08, $_start64

.code64
_start64:
    xorl    %eax, %eax
    movw    %ax, %ds
    movw    %ax, %es
    movw    %ax, %ss
    movw    %ax, %fs
    movw    %ax, %gs

    leaq    _stack_top(%rip), %rsp

    movq    mbi_phys(%rip), %rdi
    call    kernel_main

.L_hlt:
    hlt
    jmp     .L_hlt

.section .rodata
.align 8
boot_gdt:
    .quad 0x0000000000000000
    .quad 0x00AF9A000000FFFF
boot_gdt_end:

.align 4
boot_gdtr:
    .short (boot_gdt_end - boot_gdt - 1)
    .long  boot_gdt

.section .bss
.align 4096
boot_pml4:      .space 4096
boot_pdpt:      .space 4096
boot_pd0:       .space 4096
boot_pd1:       .space 4096
boot_pd2:       .space 4096
boot_pd3:       .space 4096
mbi_phys:       .space 8

.align 16
_stack_bottom:  .space 16384
_stack_top:
