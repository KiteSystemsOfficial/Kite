// Common entry table shared by the two long-lived EL0 processes.
.section .entry,"ax"
.global desktop_start, desktop_resume, desktop_yield, desktop_probe
desktop_start:
    mov x0, xzr
    bl kite_main
    brk #0
.balign 16
desktop_resume:
    ret
desktop_yield:
    svc #0
    ret
.balign 64
desktop_probe:
    ldr x0, =0x10000080000
    ldr x0, [x0]
    svc #0
    brk #0
