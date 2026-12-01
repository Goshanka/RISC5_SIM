    .section .text.init, "ax"
    .globl _start, trace_end
_start:
    la   sp, _stack_top
    call main
    la   t0, tohost
    li   t1, 1
trace_end:
    sw   t1, 0(t0)           # Spike получает код завершения через HTIF.
    li   a7, 93
    ecall                   # rv32sim возвращает результат main в a0.

    .section .tohost, "aw"
    .balign 8
    .globl tohost, fromhost
tohost:
    .dword 0
fromhost:
    .dword 0
