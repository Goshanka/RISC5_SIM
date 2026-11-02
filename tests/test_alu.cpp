#include <gtest/gtest.h>

#include "Alu.hpp"

using rv32::alu;
using rv32::AluOp;
using rv32::aluOpFor;
using rv32::branchTaken;
using rv32::Op;

namespace {
constexpr uint32_t kIntMin = 0x80000000u;  // -2147483648 как знаковое
constexpr uint32_t kIntMax = 0x7FFFFFFFu;
constexpr uint32_t kMinusOne = 0xFFFFFFFFu;
}  // namespace

TEST(Alu, AddWrapsAround) {
    EXPECT_EQ(alu(AluOp::ADD, 3, 4), 7u);
    EXPECT_EQ(alu(AluOp::ADD, kMinusOne, 1), 0u);
    EXPECT_EQ(alu(AluOp::ADD, kIntMax, 1), kIntMin);
    EXPECT_EQ(alu(AluOp::ADD, kMinusOne, kMinusOne), 0xFFFFFFFEu);  // -1 + -1 = -2
}

TEST(Alu, SubWrapsAround) {
    EXPECT_EQ(alu(AluOp::SUB, 7, 4), 3u);
    EXPECT_EQ(alu(AluOp::SUB, 0, 1), kMinusOne);
    EXPECT_EQ(alu(AluOp::SUB, kIntMin, 1), kIntMax);
    EXPECT_EQ(alu(AluOp::SUB, 5, 5), 0u);
}

TEST(Alu, Logic) {
    EXPECT_EQ(alu(AluOp::AND, 0xF0F0F0F0u, 0xFF00FF00u), 0xF000F000u);
    EXPECT_EQ(alu(AluOp::OR, 0xF0F0F0F0u, 0x0F0F0F0Fu), 0xFFFFFFFFu);
    EXPECT_EQ(alu(AluOp::XOR, 0xFFFF0000u, 0xFF00FF00u), 0x00FFFF00u);
    EXPECT_EQ(alu(AluOp::XOR, 0x1234u, 0x1234u), 0u);
    EXPECT_EQ(alu(AluOp::XOR, 0x1234u, kMinusOne), ~0x1234u);  // not
}

TEST(Alu, ShiftLeft) {
    EXPECT_EQ(alu(AluOp::SLL, 1, 0), 1u);
    EXPECT_EQ(alu(AluOp::SLL, 1, 4), 16u);
    EXPECT_EQ(alu(AluOp::SLL, 1, 31), kIntMin);
    EXPECT_EQ(alu(AluOp::SLL, 0xFFFFFFFFu, 31), kIntMin);  // старшие биты теряются
}

TEST(Alu, ShiftAmountUsesOnlyLowFiveBits) {
    EXPECT_EQ(alu(AluOp::SLL, 1, 32), 1u);                      // 32 & 31 = 0
    EXPECT_EQ(alu(AluOp::SLL, 1, 33), 2u);                      // 33 & 31 = 1
    EXPECT_EQ(alu(AluOp::SRL, 8, 35), 1u);                      // 35 & 31 = 3
    EXPECT_EQ(alu(AluOp::SRA, kIntMin, 0xFFFFFFE0u), kIntMin);  // сдвиг 0
    EXPECT_EQ(alu(AluOp::SLL, 1, 0xFFFFFFFFu), kIntMin);        // 31
}

TEST(Alu, ShiftRightLogicalFillsWithZeros) {
    EXPECT_EQ(alu(AluOp::SRL, kIntMin, 31), 1u);
    EXPECT_EQ(alu(AluOp::SRL, kMinusOne, 4), 0x0FFFFFFFu);
    EXPECT_EQ(alu(AluOp::SRL, 0x1234, 0), 0x1234u);
}

TEST(Alu, ShiftRightArithmeticKeepsSign) {
    EXPECT_EQ(alu(AluOp::SRA, kIntMin, 31), kMinusOne);
    EXPECT_EQ(alu(AluOp::SRA, kMinusOne, 4), kMinusOne);
    EXPECT_EQ(alu(AluOp::SRA, 0xFFFFFFF0u, 4), kMinusOne);  // -16 >> 4 = -1
    EXPECT_EQ(alu(AluOp::SRA, 0x7FFFFFFFu, 31), 0u);        // положительное: как логический
    EXPECT_EQ(alu(AluOp::SRA, 0x1234, 0), 0x1234u);
}

TEST(Alu, SetLessThanSigned) {
    EXPECT_EQ(alu(AluOp::SLT, 1, 2), 1u);
    EXPECT_EQ(alu(AluOp::SLT, 2, 1), 0u);
    EXPECT_EQ(alu(AluOp::SLT, 5, 5), 0u);
    EXPECT_EQ(alu(AluOp::SLT, kMinusOne, 1), 1u);  // -1 < 1
    EXPECT_EQ(alu(AluOp::SLT, 1, kMinusOne), 0u);
    EXPECT_EQ(alu(AluOp::SLT, kIntMin, kIntMax), 1u);
    EXPECT_EQ(alu(AluOp::SLT, kIntMax, kIntMin), 0u);
}

TEST(Alu, SetLessThanUnsigned) {
    EXPECT_EQ(alu(AluOp::SLTU, 1, 2), 1u);
    EXPECT_EQ(alu(AluOp::SLTU, 5, 5), 0u);
    EXPECT_EQ(alu(AluOp::SLTU, kMinusOne, 1), 0u);  // 0xFFFFFFFF не меньше 1
    EXPECT_EQ(alu(AluOp::SLTU, 1, kMinusOne), 1u);
    EXPECT_EQ(alu(AluOp::SLTU, kIntMin, kIntMax), 0u);
    EXPECT_EQ(alu(AluOp::SLTU, 0, 1), 1u);  // seqz: sltiu rd, rs, 1 даёт 1 при rs == 0
}

TEST(Alu, SltiuWithNegativeImmediateIsUnsignedComparison) {
    // sltiu rd, rs, -1: константа расширяется знаком до 0xFFFFFFFF и сравнивается без знака.
    const uint32_t imm = static_cast<uint32_t>(-1);
    EXPECT_EQ(alu(aluOpFor(Op::SLTIU), 0, imm), 1u);
    EXPECT_EQ(alu(aluOpFor(Op::SLTIU), kMinusOne, imm), 0u);
}

TEST(AluOpFor, MapsArithmeticAndImmediateForms) {
    EXPECT_EQ(aluOpFor(Op::ADD), AluOp::ADD);
    EXPECT_EQ(aluOpFor(Op::ADDI), AluOp::ADD);
    EXPECT_EQ(aluOpFor(Op::SUB), AluOp::SUB);
    EXPECT_EQ(aluOpFor(Op::SLL), AluOp::SLL);
    EXPECT_EQ(aluOpFor(Op::SLLI), AluOp::SLL);
    EXPECT_EQ(aluOpFor(Op::SLT), AluOp::SLT);
    EXPECT_EQ(aluOpFor(Op::SLTI), AluOp::SLT);
    EXPECT_EQ(aluOpFor(Op::SLTU), AluOp::SLTU);
    EXPECT_EQ(aluOpFor(Op::SLTIU), AluOp::SLTU);
    EXPECT_EQ(aluOpFor(Op::XOR), AluOp::XOR);
    EXPECT_EQ(aluOpFor(Op::XORI), AluOp::XOR);
    EXPECT_EQ(aluOpFor(Op::SRL), AluOp::SRL);
    EXPECT_EQ(aluOpFor(Op::SRLI), AluOp::SRL);
    EXPECT_EQ(aluOpFor(Op::SRA), AluOp::SRA);
    EXPECT_EQ(aluOpFor(Op::SRAI), AluOp::SRA);
    EXPECT_EQ(aluOpFor(Op::OR), AluOp::OR);
    EXPECT_EQ(aluOpFor(Op::ORI), AluOp::OR);
    EXPECT_EQ(aluOpFor(Op::AND), AluOp::AND);
    EXPECT_EQ(aluOpFor(Op::ANDI), AluOp::AND);
}

TEST(AluOpFor, AddressCalculationUsesAdd) {
    for (Op op : {Op::LB, Op::LH, Op::LW, Op::LBU, Op::LHU, Op::SB, Op::SH, Op::SW, Op::JALR,
                  Op::JAL, Op::AUIPC, Op::LUI, Op::BEQ}) {
        EXPECT_EQ(aluOpFor(op), AluOp::ADD);
    }
}

TEST(BranchTaken, EqualAndNotEqual) {
    EXPECT_TRUE(branchTaken(Op::BEQ, 5, 5));
    EXPECT_FALSE(branchTaken(Op::BEQ, 5, 6));
    EXPECT_TRUE(branchTaken(Op::BNE, 5, 6));
    EXPECT_FALSE(branchTaken(Op::BNE, 5, 5));
}

TEST(BranchTaken, SignedComparison) {
    EXPECT_TRUE(branchTaken(Op::BLT, kMinusOne, 1));  // -1 < 1
    EXPECT_FALSE(branchTaken(Op::BLT, 1, kMinusOne));
    EXPECT_FALSE(branchTaken(Op::BLT, 5, 5));
    EXPECT_TRUE(branchTaken(Op::BGE, 5, 5));
    EXPECT_TRUE(branchTaken(Op::BGE, 1, kMinusOne));
    EXPECT_FALSE(branchTaken(Op::BGE, kMinusOne, 1));
}

TEST(BranchTaken, UnsignedComparison) {
    EXPECT_FALSE(branchTaken(Op::BLTU, kMinusOne, 1));  // 0xFFFFFFFF не меньше 1
    EXPECT_TRUE(branchTaken(Op::BLTU, 1, kMinusOne));
    EXPECT_FALSE(branchTaken(Op::BLTU, 5, 5));
    EXPECT_TRUE(branchTaken(Op::BGEU, 5, 5));
    EXPECT_TRUE(branchTaken(Op::BGEU, kMinusOne, 1));
    EXPECT_FALSE(branchTaken(Op::BGEU, 1, kMinusOne));
}

TEST(BranchTaken, NonBranchIsNeverTaken) {
    EXPECT_FALSE(branchTaken(Op::ADD, 1, 1));
    EXPECT_FALSE(branchTaken(Op::JAL, 1, 1));
}
