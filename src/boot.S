// QEMU virt reset ROM. The first 2 MiB of RAM hold the firmware DTB.
// Everything downstream is shared by the accelerators and contains no OS calls.
.section .text
.global reset
reset:
    msr daifset, #15
    mrs x0, CurrentEL
    cmp x0,#8
    b.ne no_el2
    adr x0, payload
    ldr x1, =0x40400000
    mov x4, x1
    ldr x2, =payload_end
1:
    ldp x5, x6, [x0], #16
    stp x5, x6, [x1], #16
    cmp x0, x2
    b.lo 1b
    dsb sy
    ic iallu
    dsb sy
    isb
    br x4
no_el2:
    adr x0, msg
    mov x2, #0x09000000
2:
    ldrb w1,[x0],#1
    cbz w1,3f
    str w1,[x2]
    b 2b
3:  wfe
    b 3b
msg: .asciz "Kite needs ARM64 virtualisation (EL2).\n"
.ltorg
.balign 4096
payload:
.incbin "build/kernel.bin"
.balign 16
payload_end:
