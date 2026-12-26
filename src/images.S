.section .rodata,"a"
.balign 4096
.global worker_image,worker_end
worker_image:
.incbin "build/worker.bin"
.balign 4096
worker_end:
