.section .text.uefi, "ax"
.code64
.global _start_uefi
_start_uefi:
    cli

    movq    %rcx, mbi_phys(%rip)
    leaq    _stack_top(%rip), %rsp

    leaq    boot_pdpt(%rip), %rax
    orq     $3, %rax
    movq    %rax, boot_pml4(%rip)

    leaq    boot_pd0(%rip), %rax
    orq     $3, %rax
    movq    %rax, boot_pdpt(%rip)
    leaq    boot_pd1(%rip), %rax
    orq     $3, %rax
    movq    %rax, boot_pdpt + 8(%rip)
    leaq    boot_pd2(%rip), %rax
    orq     $3, %rax
    movq    %rax, boot_pdpt + 16(%rip)
    leaq    boot_pd3(%rip), %rax
    orq     $3, %rax
    movq    %rax, boot_pdpt + 24(%rip)

    leaq    boot_pd0(%rip), %rdi
    movq    $0x83, %rax
    movq    $2048, %rcx
1:  movq    %rax, (%rdi)
    movq    $0, 8(%rdi)
    addq    $0x200000, %rax
    addq    $16, %rdi
    decq    %rcx
    jnz     1b

    leaq    boot_pml4(%rip), %rax
    movq    %rax, %cr3

    xorl    %eax, %eax
    movw    %ax, %ds
    movw    %ax, %es
    movw    %ax, %ss
    movw    %ax, %fs
    movw    %ax, %gs

    movq    mbi_phys(%rip), %rdi
    call    kernel_main
.L_hlt:
    hlt
    jmp     .L_hlt
