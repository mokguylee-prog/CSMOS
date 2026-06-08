.text

.global isr_breakpoint
.type isr_breakpoint, @function
isr_breakpoint:
    pushq $0
    pushq $3
    jmp isr_common

.global isr_page_fault
.type isr_page_fault, @function
isr_page_fault:
    pushq $14
    jmp isr_common_error

.global isr_double_fault
.type isr_double_fault, @function
isr_double_fault:
    pushq $8
    jmp isr_common_error

.global isr_timer
.type isr_timer, @function
isr_timer:
    pushq $0
    pushq $32
    jmp isr_common

.macro irq_stub vector
.global isr_\vector
.type isr_\vector, @function
isr_\vector:
    pushq $0
    pushq $\vector
    jmp isr_common
.endm

irq_stub 33
irq_stub 34
irq_stub 35
irq_stub 36
irq_stub 37
irq_stub 38
irq_stub 39
irq_stub 40
irq_stub 41
irq_stub 42
irq_stub 43
irq_stub 44
irq_stub 45
irq_stub 46
irq_stub 47

isr_common_error:
isr_common:
    cld
    pushq %rax
    pushq %rbx
    pushq %rcx
    pushq %rdx
    pushq %rsi
    pushq %rdi
    pushq %rbp
    pushq %r8
    pushq %r9
    pushq %r10
    pushq %r11
    pushq %r12
    pushq %r13
    pushq %r14
    pushq %r15

    movq 120(%rsp), %rdi
    movq 128(%rsp), %rsi
    movq %rsp, %rdx
    call isr_dispatch

    popq %r15
    popq %r14
    popq %r13
    popq %r12
    popq %r11
    popq %r10
    popq %r9
    popq %r8
    popq %rbp
    popq %rdi
    popq %rsi
    popq %rdx
    popq %rcx
    popq %rbx
    popq %rax
    addq $16, %rsp
    iretq
