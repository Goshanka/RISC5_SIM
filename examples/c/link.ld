/* Раскладка программы в памяти симулятора (1 МБ с адреса 0). */
ENTRY(_start)

MEMORY
{
    RAM (rwx) : ORIGIN = 0x00000000, LENGTH = 1M
}

SECTIONS
{
    .text   : { *(.text.init) *(.text*) }                    > RAM  /* код, _start первым */
    .rodata : { *(.rodata*) }                                > RAM  /* константы */
    .data   : { *(.data*) *(.sdata*) }                       > RAM  /* глобальные с начальным значением */
    .bss    : { *(.bss*) *(.sbss*) *(COMMON) }               > RAM  /* глобальные, равные нулю */

    _stack_top = ORIGIN(RAM) + LENGTH(RAM);                         /* стек растёт вниз от конца памяти */
}
