#include <gtest/gtest.h>

#include "Decoder.hpp"

using rv32::decode;
using rv32::Instruction;
using rv32::Op;

namespace {

void expectInstr(uint32_t raw, Op op, unsigned rd, unsigned rs1, unsigned rs2, int32_t imm) {
    const Instruction in = decode(raw);
    EXPECT_EQ(in.op, op) << std::hex << "raw=0x" << raw;
    EXPECT_EQ(in.rd, rd) << std::hex << "raw=0x" << raw;
    EXPECT_EQ(in.rs1, rs1) << std::hex << "raw=0x" << raw;
    EXPECT_EQ(in.rs2, rs2) << std::hex << "raw=0x" << raw;
    EXPECT_EQ(in.imm, imm) << std::hex << "raw=0x" << raw;
    EXPECT_EQ(in.raw, raw);
}

}  // namespace

// Слова, собранные вручную в этапе 0.3 (и проверенные в Venus).
TEST(Decoder, HandEncodedProgram) {
    expectInstr(0x00300293, Op::ADDI, 5, 0, 0, 3);  // addi x5, x0, 3
    expectInstr(0x00400313, Op::ADDI, 6, 0, 0, 4);  // addi x6, x0, 4
    expectInstr(0x006283B3, Op::ADD, 7, 5, 6, 0);   // add  x7, x5, x6
}

// По одной команде на каждую операцию RV32I. Слова получены независимым кодировщиком.
TEST(Decoder, EveryOperation) {
    expectInstr(0x014501B3, Op::ADD, 3, 10, 20, 0);            // add x3,x10,x20
    expectInstr(0x414501B3, Op::SUB, 3, 10, 20, 0);            // sub x3,x10,x20
    expectInstr(0x014511B3, Op::SLL, 3, 10, 20, 0);            // sll x3,x10,x20
    expectInstr(0x014521B3, Op::SLT, 3, 10, 20, 0);            // slt x3,x10,x20
    expectInstr(0x014531B3, Op::SLTU, 3, 10, 20, 0);           // sltu x3,x10,x20
    expectInstr(0x014541B3, Op::XOR, 3, 10, 20, 0);            // xor x3,x10,x20
    expectInstr(0x014551B3, Op::SRL, 3, 10, 20, 0);            // srl x3,x10,x20
    expectInstr(0x414551B3, Op::SRA, 3, 10, 20, 0);            // sra x3,x10,x20
    expectInstr(0x014561B3, Op::OR, 3, 10, 20, 0);             // or x3,x10,x20
    expectInstr(0x014571B3, Op::AND, 3, 10, 20, 0);            // and x3,x10,x20
    expectInstr(0xFF950193, Op::ADDI, 3, 10, 0, -7);           // addi x3,x10,-7
    expectInstr(0x80052193, Op::SLTI, 3, 10, 0, -2048);        // slti x3,x10,-2048
    expectInstr(0x7FF53193, Op::SLTIU, 3, 10, 0, 2047);        // sltiu x3,x10,2047
    expectInstr(0xFFF54193, Op::XORI, 3, 10, 0, -1);           // xori x3,x10,-1
    expectInstr(0x55556193, Op::ORI, 3, 10, 0, 1365);          // ori x3,x10,1365
    expectInstr(0xF0057193, Op::ANDI, 3, 10, 0, -256);         // andi x3,x10,-256
    expectInstr(0x00551193, Op::SLLI, 3, 10, 0, 5);            // slli x3,x10,5
    expectInstr(0x01155193, Op::SRLI, 3, 10, 0, 17);           // srli x3,x10,17
    expectInstr(0x41F55193, Op::SRAI, 3, 10, 0, 31);           // srai x3,x10,31
    expectInstr(0xFF450183, Op::LB, 3, 10, 0, -12);            // lb x3,-12(x10)
    expectInstr(0xFF451183, Op::LH, 3, 10, 0, -12);            // lh x3,-12(x10)
    expectInstr(0xFF452183, Op::LW, 3, 10, 0, -12);            // lw x3,-12(x10)
    expectInstr(0xFF454183, Op::LBU, 3, 10, 0, -12);           // lbu x3,-12(x10)
    expectInstr(0xFF455183, Op::LHU, 3, 10, 0, -12);           // lhu x3,-12(x10)
    expectInstr(0xFF450A23, Op::SB, 0, 10, 20, -12);           // sb x20,-12(x10)
    expectInstr(0xFF451A23, Op::SH, 0, 10, 20, -12);           // sh x20,-12(x10)
    expectInstr(0xFF452A23, Op::SW, 0, 10, 20, -12);           // sw x20,-12(x10)
    expectInstr(0xF9450EE3, Op::BEQ, 0, 10, 20, -100);         // beq x10,x20,-100
    expectInstr(0xF9451EE3, Op::BNE, 0, 10, 20, -100);         // bne x10,x20,-100
    expectInstr(0xF9454EE3, Op::BLT, 0, 10, 20, -100);         // blt x10,x20,-100
    expectInstr(0xF9455EE3, Op::BGE, 0, 10, 20, -100);         // bge x10,x20,-100
    expectInstr(0xF9456EE3, Op::BLTU, 0, 10, 20, -100);        // bltu x10,x20,-100
    expectInstr(0xF9457EE3, Op::BGEU, 0, 10, 20, -100);        // bgeu x10,x20,-100
    expectInstr(0x3E8001EF, Op::JAL, 3, 0, 0, 1000);           // jal x3,1000
    expectInstr(0xFF8501E7, Op::JALR, 3, 10, 0, -8);           // jalr x3,-8(x10)
    expectInstr(0x123451B7, Op::LUI, 3, 0, 0, 305418240);      // lui x3,0x12345
    expectInstr(0xABCDE197, Op::AUIPC, 3, 0, 0, -1412571136);  // auipc x3,0xABCDE
    expectInstr(0x00000073, Op::ECALL, 0, 0, 0, 0);            // ecall
    expectInstr(0x00100073, Op::EBREAK, 0, 0, 0, 0);           // ebreak
    expectInstr(0x0FF0000F, Op::FENCE, 0, 0, 0, 0);            // fence
}

TEST(Decoder, SubDiffersFromAddOnlyByFunct7) { expectInstr(0x406283B3, Op::SUB, 7, 5, 6, 0); }

TEST(Decoder, ITypeImmediateIsSignExtended) {
    expectInstr(0xFFF00093, Op::ADDI, 1, 0, 0, -1);     // addi x1, x0, -1
    expectInstr(0xFFF13093, Op::SLTIU, 1, 2, 0, -1);    // imm не обнуляется для sltiu
    expectInstr(0x7FF00093, Op::ADDI, 1, 0, 0, 2047);   // максимум
    expectInstr(0x80000093, Op::ADDI, 1, 0, 0, -2048);  // минимум
}

TEST(Decoder, ShiftAmountIsFiveBitsUnsigned) {
    expectInstr(0x01F11093, Op::SLLI, 1, 2, 0, 31);  // slli x1, x2, 31
    expectInstr(0x40315093, Op::SRAI, 1, 2, 0, 3);   // srai x1, x2, 3
}

TEST(Decoder, LoadAndStoreOffsets) {
    expectInstr(0x00412303, Op::LW, 6, 2, 0, 4);   // lw x6, 4(x2)
    expectInstr(0xFF812303, Op::LW, 6, 2, 0, -8);  // lw x6, -8(x2)
    expectInstr(0x00512423, Op::SW, 0, 2, 5, 8);   // sw x5, 8(x2)
    expectInstr(0xFE512E23, Op::SW, 0, 2, 5, -4);  // sw x5, -4(x2)
}

TEST(Decoder, BranchImmediateBitsAreScrambled) {
    expectInstr(0x00209463, Op::BNE, 0, 1, 2, 8);      // bne x1, x2, +8
    expectInstr(0xFE208EE3, Op::BEQ, 0, 1, 2, -4);     // beq x1, x2, -4
    expectInstr(0x7E20FFE3, Op::BGEU, 0, 1, 2, 4094);  // максимум
    expectInstr(0x8020C063, Op::BLT, 0, 1, 2, -4096);  // минимум
}

TEST(Decoder, JalImmediate) {
    expectInstr(0x000000EF, Op::JAL, 1, 0, 0, 0);
    expectInstr(0x001000EF, Op::JAL, 1, 0, 0, 2048);  // бит imm[11]
    expectInstr(0xFFFFF06F, Op::JAL, 0, 0, 0, -2);
    expectInstr(0x7FFFF0EF, Op::JAL, 1, 0, 0, 1048574);   // максимум
    expectInstr(0x800000EF, Op::JAL, 1, 0, 0, -1048576);  // минимум
}

TEST(Decoder, JalrIsRet) {
    expectInstr(0x00008067, Op::JALR, 0, 1, 0, 0);  // jalr x0, 0(x1)
    expectInstr(0xFFC280E7, Op::JALR, 1, 5, 0, -4);
}

TEST(Decoder, UpperImmediates) {
    expectInstr(0x123452B7, Op::LUI, 5, 0, 0, 0x12345000);
    expectInstr(0xFFFFF0B7, Op::LUI, 1, 0, 0, -4096);  // 0xFFFFF000
    expectInstr(0x00001197, Op::AUIPC, 3, 0, 0, 4096);
}

TEST(Decoder, SystemCallsMustMatchExactly) {
    expectInstr(0x00000073, Op::ECALL, 0, 0, 0, 0);
    expectInstr(0x00100073, Op::EBREAK, 0, 0, 0, 0);
    EXPECT_EQ(decode(0x00200073).op, Op::ILLEGAL);  // uret
    EXPECT_EQ(decode(0x30200073).op, Op::ILLEGAL);  // mret
    EXPECT_EQ(decode(0x300022F3).op, Op::ILLEGAL);  // csrrs x5, mstatus, x0
}

TEST(Decoder, IllegalInstructions) {
    EXPECT_EQ(decode(0x00000000).op, Op::ILLEGAL);  // нулевое слово
    EXPECT_EQ(decode(0xFFFFFFFF).op, Op::ILLEGAL);
    EXPECT_EQ(decode(0x026283B3).op, Op::ILLEGAL);  // mul: расширение M не поддерживается
    EXPECT_EQ(decode(0x02005093).op, Op::ILLEGAL);  // srli с funct7 != 0 / 0x20
    EXPECT_EQ(decode(0x02009093).op, Op::ILLEGAL);  // slli с funct7 != 0
    EXPECT_EQ(decode(0x00009067).op, Op::ILLEGAL);  // jalr с funct3 != 0
    EXPECT_EQ(decode(0x00003003).op, Op::ILLEGAL);  // load с funct3 = 3 (ld, это RV64)
    EXPECT_EQ(decode(0x00003023).op, Op::ILLEGAL);  // store с funct3 = 3 (sd)
    EXPECT_EQ(decode(0x00002063).op, Op::ILLEGAL);  // branch с funct3 = 2
    EXPECT_EQ(decode(0x0000100F).op, Op::ILLEGAL);  // fence.i
}

TEST(Decoder, IllegalKeepsRawWord) {
    const Instruction in = decode(0x12345678);
    EXPECT_EQ(in.op, Op::ILLEGAL);
    EXPECT_EQ(in.raw, 0x12345678u);
}
