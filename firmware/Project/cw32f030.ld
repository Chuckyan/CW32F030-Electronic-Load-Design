MEMORY
{
  /* 预留末尾 2 页 Flash: Page 126 (0xFC00, 电池曲线记录) + Page 127 (0xFE00, 系统参数) */
  FLASH (rx)      : ORIGIN = 0x00000000, LENGTH = 0xFC00
  RAM (xrw)       : ORIGIN = 0x20000000, LENGTH = 8K
}

ENTRY(Reset_Handler)

SECTIONS
{
  .text :
  {
    KEEP(*(.isr_vector))
    *(.text)
    *(.text.*)
    *(.rodata)
    *(.rodata.*)
    . = ALIGN(4);
    _etext = .;
  } > FLASH

  .data :
  {
    . = ALIGN(4);
    _sdata = .;
    *(.data)
    *(.data.*)
    . = ALIGN(4);
    _edata = .;
  } > RAM AT > FLASH
  _sidata = LOADADDR(.data);

  .bss :
  {
    . = ALIGN(4);
    _sbss = .;
    *(.bss)
    *(.bss.*)
    *(COMMON)
    . = ALIGN(4);
    _ebss = .;
    PROVIDE(end = .);
  } > RAM

  /* Set stack top to end of RAM */
  _estack = ORIGIN(RAM) + LENGTH(RAM);
}
