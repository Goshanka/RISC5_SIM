#ifndef RV32SIM_RISCV_TEST_H
#define RV32SIM_RISCV_TEST_H

#define TESTNUM gp
#define RVTEST_RV32U

#define RVTEST_CODE_BEGIN       \
    .section .text.init, "ax";  \
    .balign 4;                  \
    .globl _start;              \
_start:                         \
    li TESTNUM, 0;

#define RVTEST_CODE_END

#define RVTEST_DATA_BEGIN .balign 16;
#define RVTEST_DATA_END

#define RVTEST_PASS \
    li a0, 0;       \
    li a7, 93;      \
    ecall;

#define RVTEST_FAIL      \
    mv a0, TESTNUM;      \
    bnez a0, 1f;        \
    li a0, 1;           \
1:  li a7, 93;          \
    ecall;

#endif
