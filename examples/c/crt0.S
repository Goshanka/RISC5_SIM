# Стартовый код: устанавливает стек, вызывает main, завершает программу с кодом возврата main.
    .section .text.init
    .globl _start
_start:
    la   sp, _stack_top     # sp = конец памяти (символ задаёт link.ld)
    call main               # a0 = main()
    li   a7, 93             # ecall 93 = exit(a0)
    ecall
