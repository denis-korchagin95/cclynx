.section .text.boot
.global _start
_start:
    adrp x0, stack_top
    add x0, x0, :lo12:stack_top
    mov sp, x0

    adrp x0, vectors
    add x0, x0, :lo12:vectors
    msr vbar_el1, x0

    mrs x0, sctlr_el1
    orr x0, x0, #2
    msr sctlr_el1, x0
    isb

    adrp x0, bss_start
    add x0, x0, :lo12:bss_start
    adrp x1, bss_end
    add x1, x1, :lo12:bss_end
1:
    cmp x0, x1
    b.hs 2f
    str xzr, [x0], #8
    b 1b
2:
    bl wrapper_main
3:
    b 3b

.text
.global wrapper_semihosting_call
.type wrapper_semihosting_call, %function
wrapper_semihosting_call:
    hlt #0xf000
    ret
.size wrapper_semihosting_call, .-wrapper_semihosting_call

.global wrapper_read_esr
.type wrapper_read_esr, %function
wrapper_read_esr:
    mrs x0, esr_el1
    ret
.size wrapper_read_esr, .-wrapper_read_esr

.global wrapper_read_elr
.type wrapper_read_elr, %function
wrapper_read_elr:
    mrs x0, elr_el1
    ret
.size wrapper_read_elr, .-wrapper_read_elr

.balign 2048
vectors:
.rept 16
    .balign 128
    b wrapper_exception
.endr
