ENTRY(observer_record)
SECTIONS {
 . = 0;
 .text : { *(.text*) *(.rodata*) }
 .forbidden : { *(.data*) *(.bss*) *(.got*) *(COMMON) }
 ASSERT(SIZEOF(.forbidden) == 0, "Position-independent with caller-owned state")
 /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment*) *(.note*) }
}
