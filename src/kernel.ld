ENTRY(kite_reset)
SECTIONS {
    . = 0x40400000;
    .text : { KEEP(*(.start)) *(.text*) }
    . = ALIGN(4096);
    text_end = .;
    .rodata : { *(.rodata*) }
    . = ALIGN(4096);
    ro_end = .;
    .data : { *(.data*) *(.got*) }
    . = ALIGN(4096);
    bss_start = .;
    .bss (NOLOAD) : { *(.bss*) *(COMMON) }
    . = ALIGN(4096);
    bss_end = .;
    ASSERT(. < 0x41c00000, "kernel overlaps exception stacks")
    /DISCARD/ : { *(.note*) *(.eh_frame*) *(.comment*) }
}
