/* Раскладка 1 МБ памяти. Для Spike можно задать ram_base через --defsym. */
ENTRY(_start)

MEMORY
{
    RAM (rwx) : ORIGIN = DEFINED(ram_base) ? ram_base : 0x00000000, LENGTH = 1M
}

SECTIONS
{
    .text   : { *(.text.init) *(.text*) }                    > RAM  /* код, _start первым */
    .rodata : { *(.rodata*) }                                > RAM  /* константы */
    .data   : { *(.data*) *(.sdata*) }                       > RAM  /* глобальные с начальным значением */
    .tohost : { *(.tohost) }                                > RAM  /* обмен со Spike */
    .bss    : { *(.bss*) *(.sbss*) *(COMMON) }               > RAM  /* глобальные, равные нулю */

    _stack_top = ORIGIN(RAM) + LENGTH(RAM);                         /* стек растёт вниз от конца памяти */
}
