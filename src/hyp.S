// EL2 vectors. EL0 cannot issue these calls. While the virtual CPU runs,
// even an HVC from its kernel is dispatched strictly as a guest request.
.text
.balign 2048
.global hyp_vectors
hyp_vectors:
.rept 8
    b hyp_fault
    .balign 128
.endr
    b hyp_sync
    .balign 128
    b hyp_irq
    .balign 128
.rept 6
    b hyp_fault
    .balign 128
.endr
hyp_fault:
    mrs x0,esr_el2
    mrs x1,elr_el2
    mrs x2,far_el2
    bl hypFatal
    b hyp_fault
hyp_irq:
    sub sp,sp,#800
    stp x0,x1,[sp]
    mov x1,#1
    b hyp_save
hyp_sync:
    sub sp,sp,#800
    stp x0,x1,[sp]
    mov x1,#0
hyp_save:
    .irp n,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30
        str x\n,[sp,#(8*\n)]
    .endr
    mrs x2,elr_el2
    mrs x3,spsr_el2
    stp x2,x3,[sp,#248]
    mrs x2,fpcr
    mrs x3,fpsr
    stp x2,x3,[sp,#264]
    add x2,sp,#288
    .irp n,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
        str q\n,[x2],#16
    .endr
    mov x0,sp
    bl hypExit
    add x2,sp,#288
    .irp n,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
        ldr q\n,[x2],#16
    .endr
    ldp x2,x3,[sp,#264]
    msr fpcr,x2
    msr fpsr,x3
    ldp x2,x3,[sp,#248]
    msr elr_el2,x2
    msr spsr_el2,x3
    .irp n,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30
        ldr x\n,[sp,#(8*\n)]
    .endr
    ldp x0,x1,[sp]
    add sp,sp,#800
    isb
    eret
.section .rodata
.balign 8
.global guestDT,guestDTend
guestDT:
.incbin "build/linux.dtb"
guestDTend:
