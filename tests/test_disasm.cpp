#include <gtest/gtest.h>

#include <sstream>

#include "Disasm.hpp"

using rv32::decode;
using rv32::disassemble;

namespace {

struct Case {
    uint32_t pc;
    uint32_t raw;
    const char* text;
};

}  // namespace

// Эталон: вывод riscv64-unknown-elf-objdump -d (binutils) без меток "<...>" и комментариев "# ...".
TEST(Disasm, MatchesObjdump) {
    const Case cases[] = {
        {0x0, 0x12345537, "lui\ta0,0x12345"},
        {0x4, 0xfffff2b7, "lui\tt0,0xfffff"},
        {0x8, 0x00010597, "auipc\ta1,0x10"},
        {0xc, 0x068000ef, "jal\t74"},
        {0x10, 0xff1ff06f, "j\t0"},
        {0x14, 0x0600036f, "jal\tt1,74"},
        {0x18, 0x00008067, "ret"},
        {0x1c, 0x000500e7, "jalr\ta0"},
        {0x20, 0x008582e7, "jalr\tt0,8(a1)"},
        {0x24, 0x00028067, "jr\tt0"},
        {0x28, 0xfcb50ce3, "beq\ta0,a1,0"},
        {0x2c, 0x04051463, "bnez\ta0,74"},
        {0x30, 0x04b00263, "beq\tzero,a1,74"},
        {0x34, 0x04b54063, "blt\ta0,a1,74"},
        {0x38, 0x02b04e63, "bgtz\ta1,74"},
        {0x3c, 0x0205cc63, "bltz\ta1,74"},
        {0x40, 0x02b55a63, "bge\ta0,a1,74"},
        {0x44, 0x02b05863, "blez\ta1,74"},
        {0x48, 0x0205d663, "bgez\ta1,74"},
        {0x4c, 0x02b56463, "bltu\ta0,a1,74"},
        {0x50, 0x02b57263, "bgeu\ta0,a1,74"},
        {0x54, 0xfff10503, "lb\ta0,-1(sp)"},
        {0x58, 0x00211503, "lh\ta0,2(sp)"},
        {0x5c, 0x00812503, "lw\ta0,8(sp)"},
        {0x60, 0x0005c503, "lbu\ta0,0(a1)"},
        {0x64, 0x0645d503, "lhu\ta0,100(a1)"},
        {0x68, 0xfea10e23, "sb\ta0,-4(sp)"},
        {0x6c, 0x00a11323, "sh\ta0,6(sp)"},
        {0x70, 0x7ea12fa3, "sw\ta0,2047(sp)"},
        {0x74, 0x00000013, "nop"},
        {0x78, 0xffb00513, "li\ta0,-5"},
        {0x7c, 0x00058513, "mv\ta0,a1"},
        {0x80, 0xff010113, "addi\tsp,sp,-16"},
        {0x84, 0x00158513, "addi\ta0,a1,1"},
        {0x88, 0xffd5a513, "slti\ta0,a1,-3"},
        {0x8c, 0x0015b513, "seqz\ta0,a1"},
        {0x90, 0x0055b513, "sltiu\ta0,a1,5"},
        {0x94, 0xfff5c513, "not\ta0,a1"},
        {0x98, 0x0075c513, "xori\ta0,a1,7"},
        {0x9c, 0x0ff5e513, "ori\ta0,a1,255"},
        {0xa0, 0x8005f513, "andi\ta0,a1,-2048"},
        {0xa4, 0x00359513, "slli\ta0,a1,0x3"},
        {0xa8, 0x01f5d513, "srli\ta0,a1,0x1f"},
        {0xac, 0x4015d513, "srai\ta0,a1,0x1"},
        {0xb0, 0x00c58533, "add\ta0,a1,a2"},
        {0xb4, 0x40c58533, "sub\ta0,a1,a2"},
        {0xb8, 0x40c00533, "neg\ta0,a2"},
        {0xbc, 0x00c59533, "sll\ta0,a1,a2"},
        {0xc0, 0x00c5a533, "slt\ta0,a1,a2"},
        {0xc4, 0x0005a533, "sltz\ta0,a1"},
        {0xc8, 0x00c02533, "sgtz\ta0,a2"},
        {0xcc, 0x00c5b533, "sltu\ta0,a1,a2"},
        {0xd0, 0x00c03533, "snez\ta0,a2"},
        {0xd4, 0x00c5c533, "xor\ta0,a1,a2"},
        {0xd8, 0x00c5d533, "srl\ta0,a1,a2"},
        {0xdc, 0x40c5d533, "sra\ta0,a1,a2"},
        {0xe0, 0x00c5e533, "or\ta0,a1,a2"},
        {0xe4, 0x00c5f533, "and\ta0,a1,a2"},
        {0xe8, 0x0ff0000f, "fence"},
        {0xec, 0x0330000f, "fence\trw,rw"},
        {0xf0, 0x8330000f, "fence.tso"},
        {0xf4, 0x00000073, "ecall"},
        {0xf8, 0x00100073, "ebreak"},
        {0x0, 0x00858067, "jr\t8(a1)"},
        {0x4, 0x008580e7, "jalr\t8(a1)"},
        {0x8, 0xffc080e7, "jalr\t-4(ra)"},
        {0x10, 0x000080e7, "jalr\tra"},
        {0x28, 0x00150013, "addi\tzero,a0,1"},
        {0x2c, 0x00000513, "li\ta0,0"},
        {0x30, 0x00001037, "lui\tzero,0x1"},
    };
    for (const Case& c : cases) {
        EXPECT_EQ(disassemble(decode(c.raw), c.pc), c.text) << std::hex << "raw=0x" << c.raw;
    }
}

TEST(Disasm, BackwardBranchTarget) {
    // beq a0,a1,-40 по адресу 0x28 -> цель 0
    EXPECT_EQ(disassemble(decode(0xfcb50ce3), 0x28), "beq\ta0,a1,0");
    // та же команда по адресу 0x80000028 -> 0x80000000
    EXPECT_EQ(disassemble(decode(0xfcb50ce3), 0x80000028), "beq\ta0,a1,80000000");
}

TEST(Disasm, FenceSets) {
    EXPECT_EQ(disassemble(decode(0x0ff0000f), 0), "fence");
    EXPECT_EQ(disassemble(decode(0x0330000f), 0), "fence\trw,rw");
    EXPECT_EQ(disassemble(decode(0x8330000f), 0), "fence.tso");
    EXPECT_EQ(disassemble(decode(0x0010000f), 0), "fence\t0,w");
}

TEST(Disasm, IllegalIsWord) {
    EXPECT_EQ(disassemble(decode(0xffffffff), 0), ".word\t0xffffffff");
    EXPECT_EQ(disassemble(decode(0x00000000), 0), ".word\t0x00000000");
}

TEST(Disasm, RangeListing) {
    rv32::Memory memory(64, 0);
    memory.write32(0, 0x00300293);  // li t0,3
    memory.write32(4, 0x006283b3);  // add t2,t0,t1
    std::ostringstream os;
    rv32::disassembleRange(os, memory, 0, 10);  // 2 полных слова + хвост, который пропускается
    EXPECT_EQ(os.str(),
              "   0:\t00300293          \tli\tt0,3\n"
              "   4:\t006283b3          \tadd\tt2,t0,t1\n");
}
