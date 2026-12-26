.section .start,"ax"
.global kite_reset
kite_reset:
    ldr x0, =bss_start
    ldr x1, =bss_end
1:  cmp x0,x1
    b.hs 2f
    stp xzr,xzr,[x0],#16
    b 1b
2:  mov x12,#0
    b per_cpu
.global secondary_reset
secondary_reset:
    msr daifset,#15
    mov x12,x0
per_cpu:
    ldr x0, =0x41e00000
    sub x0,x0,x12,lsl #18
    mov sp, x0
    ldr x0, =0x42000000
    sub x0,x0,x12,lsl #18
    msr sp_el1, x0
    mov x0, #(1 << 31)
    msr hcr_el2, x0
    msr cptr_el2,xzr
    msr vttbr_el2,xzr
    msr cntvoff_el2,xzr
    mov x0,#3
    msr cnthctl_el2,x0
    mov x0,#9
    msr icc_sre_el2,x0
    isb
    mov x0,#1
    msr icc_sre_el1,x0
    mov x0,#(3<<20)
    msr cpacr_el1,x0
    ldr x0,=0x30d00800
    msr sctlr_el1,x0
    ldr x0,=hyp_vectors
    msr vbar_el2,x0
    ldr x0,=el1_vectors
    msr vbar_el1,x0
    mov x0,#0x3c5
    msr spsr_el2,x0
    adr x0,host
    msr elr_el2,x0
    isb
    eret
host:
    cbz x12, primary
    mov x0,x12
    bl secondary
primary:
    bl supervisor
1:  wfe
    b 1b
// CPU_ON is a firmware call, never exposed to the Linux guest.
.global start_worker
start_worker:
    stp x29,x30,[sp,#-16]!
    mov x1,x0
    mov x3,x0
    mov x0,#3
    movk x0,#0xc400,lsl #16
    adr x2,secondary_reset
    smc #0
    ldp x29,x30,[sp],#16
    ret
.ltorg
.macro vector target
    b \target
    .balign 128
.endm
.balign 2048
el1_vectors:
.rept 8
    vector die
.endr
    vector user_sync
    vector user_irq
.rept 6
    vector die
.endr
die:
    msr daifset,#15
    mrs x0, esr_el1
    mrs x1, elr_el1
    mrs x2, far_el1
    bl fatal
    b die

// A kernel stack owns the return continuation. Never load EL1's stack
// pointer from an EL0 register. Include the SIMD and floating-point state.
.text
.global resume
resume:
    stp x29,x30,[sp,#-16]!
    stp x27,x28,[sp,#-16]!
    stp x25,x26,[sp,#-16]!
    stp x23,x24,[sp,#-16]!
    stp x21,x22,[sp,#-16]!
    stp x19,x20,[sp,#-16]!
    stp x0,xzr,[sp,#-16]!
    ldp x1,x2,[x0,#248]
    msr sp_el0,x1
    msr elr_el1,x2
    ldp x1,x2,[x0,#264]
    msr spsr_el1,x1
    msr fpcr,x2
    ldr x1,[x0,#280]
    msr fpsr,x1
    add x1,x0,#288
    .irp n,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
        ldr q\n,[x1],#16
    .endr
    .irp n,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30
        ldr x\n,[x0,#(8*\n)]
    .endr
    ldp x0,x1,[x0]
    eret
user_irq:
    stp x0,x1,[sp,#-16]!
    mov x0,#1
    str x0,[sp,#24]
    b save_context
user_sync:
    stp x0,x1,[sp,#-16]!
save_context:
    ldr x0,[sp,#16]
    .irp n,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30
        str x\n,[x0,#(8*\n)]
    .endr
    ldp x1,x2,[sp],#16
    stp x1,x2,[x0]
    mrs x1,sp_el0
    mrs x2,elr_el1
    stp x1,x2,[x0,#248]
    mrs x1,spsr_el1
    mrs x2,fpcr
    stp x1,x2,[x0,#264]
    mrs x1,fpsr
    str x1,[x0,#280]
    add x1,x0,#288
    .irp n,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
        str q\n,[x1],#16
    .endr
    ldp x1,x0,[sp],#16
    ldp x19,x20,[sp],#16
    ldp x21,x22,[sp],#16
    ldp x23,x24,[sp],#16
    ldp x25,x26,[sp],#16
    ldp x27,x28,[sp],#16
    ldp x29,x30,[sp],#16
    ret
