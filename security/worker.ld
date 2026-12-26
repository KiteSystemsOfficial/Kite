ENTRY(enter)
SECTIONS {
  . = 0x10000000000;
  .text : { KEEP(*(.entry)) *(.text*) *(.ltext*) *(.rodata*) *(.lrodata*) }
  ASSERT(enter == 0x10000000000 && SIZEOF(.text) <= 0x20000, "worker code bounds")
  . = 0x10000020000;
  .data : { *(.data*) *(.ldata*) *(.got*) }
  .bss : { *(.bss*) *(.lbss*) *(COMMON) }
  ASSERT(SIZEOF(.data) == 0 && . <= 0x10000080000, "worker data bounds")
  /DISCARD/ : { *(.comment*) *(.eh_frame*) *(.note*) }
}
