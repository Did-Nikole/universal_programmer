ENTRY(Reset_Handler)

MEMORY
{
    /* Sectors 0..3 (64 KB @ 0x08000000) reserved for SD-Card Auto-Updater Bootloader. */
    FLASH  (rx)  : ORIGIN = 0x08010000, LENGTH = 960K
    RAM    (xrw) : ORIGIN = 0x20000000, LENGTH = 128K
    CCMRAM (xrw) : ORIGIN = 0x10000000, LENGTH = 64K
}

_estack = ORIGIN(RAM) + LENGTH(RAM);

SECTIONS
{
    .isr_vector :
    {
        . = ALIGN(4);
        KEEP(*(.isr_vector))
        . = ALIGN(4);
    } >FLASH

    /* Fixed-address AppHeader_t ('ADUP' + version) read by bootloader on fresh EEPROM. */
    .app_header 0x08010200 :
    {
        . = ALIGN(4);
        KEEP(*(.app_header))
        . = ALIGN(4);
    } >FLASH

    .text :
    {
        . = ALIGN(4);
        *(.text)
        *(.text*)
        *(.rodata)
        *(.rodata*)
        . = ALIGN(4);
        _etext = .;
    } >FLASH

    _sidata = LOADADDR(.data);

    .data :
    {
        . = ALIGN(4);
        _sdata = .;
        *(.data)
        *(.data*)
        . = ALIGN(4);
        _edata = .;
    } >RAM AT> FLASH

    .bss :
    {
        . = ALIGN(4);
        _sbss = .;
        *(.bss)
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
        PROVIDE(end = _ebss);
        PROVIDE(_end = _ebss);
    } >RAM
}
