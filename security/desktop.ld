ENTRY(desktop_start)
PHDRS { code PT_LOAD FLAGS(5); state PT_LOAD FLAGS(6); }
SECTIONS {
  . = 0x18000000000;
  .text : { KEEP(*(.entry)) *(.text*) *(.ltext*) *(.rodata*) *(.lrodata*) } :code
  ASSERT(desktop_start == 0x18000000000 && desktop_resume == 0x18000000010, "UI entry")
  ASSERT(desktop_probe == 0x18000000040, "domain probe")
  . = ALIGN(4096);
  .data : { *(.data*) *(.ldata*) *(.got*) } :state
  .bss : { *(.bss*) *(.lbss*) *(COMMON) } :state
  ASSERT(. < 0x18001000000, "UI memory budget")
  disk = 0x18002800000;
  /DISCARD/ : { *(.comment*) *(.eh_frame*) *(.note*) }
}
