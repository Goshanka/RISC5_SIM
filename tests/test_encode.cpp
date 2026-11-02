#include <gtest/gtest.h>

#include "Decoder.hpp"
#include "Encode.hpp"

// Слова ниже посчитаны независимым скриптом по спецификации (см. тесты декодера).
TEST(Encode, MatchesIndependentlyComputedWords) {
    EXPECT_EQ(enc::addi(5, 0, 3), 0x00300293u);
    EXPECT_EQ(enc::addi(6, 0, 4), 0x00400313u);
    EXPECT_EQ(enc::add(7, 5, 6), 0x006283B3u);
    EXPECT_EQ(enc::addi(1, 0, -1), 0xFFF00093u);
    EXPECT_EQ(enc::sub(7, 5, 6), 0x406283B3u);
    EXPECT_EQ(enc::srai(1, 2, 3), 0x40315093u);
    EXPECT_EQ(enc::slli(1, 2, 31), 0x01F11093u);
    EXPECT_EQ(enc::sltiu(1, 2, -1), 0xFFF13093u);
    EXPECT_EQ(enc::lw(6, 4, 2), 0x00412303u);
    EXPECT_EQ(enc::lw(6, -8, 2), 0xFF812303u);
    EXPECT_EQ(enc::lbu(1, 0, 2), 0x00014083u);
    EXPECT_EQ(enc::sw(5, 8, 2), 0x00512423u);
    EXPECT_EQ(enc::sw(5, -4, 2), 0xFE512E23u);
    EXPECT_EQ(enc::beq(1, 2, -4), 0xFE208EE3u);
    EXPECT_EQ(enc::bne(1, 2, 8), 0x00209463u);
    EXPECT_EQ(enc::bgeu(1, 2, 4094), 0x7E20FFE3u);
    EXPECT_EQ(enc::blt(1, 2, -4096), 0x8020C063u);
    EXPECT_EQ(enc::jal(1, 2048), 0x001000EFu);
    EXPECT_EQ(enc::jal(0, -2), 0xFFFFF06Fu);
    EXPECT_EQ(enc::jal(1, 1048574), 0x7FFFF0EFu);
    EXPECT_EQ(enc::jal(1, -1048576), 0x800000EFu);
    EXPECT_EQ(enc::jalr(0, 0, 1), 0x00008067u);
    EXPECT_EQ(enc::jalr(1, -4, 5), 0xFFC280E7u);
    EXPECT_EQ(enc::lui(5, 0x12345), 0x123452B7u);
    EXPECT_EQ(enc::lui(1, 0xFFFFF), 0xFFFFF0B7u);
    EXPECT_EQ(enc::auipc(3, 1), 0x00001197u);
    EXPECT_EQ(enc::ecall(), 0x00000073u);
    EXPECT_EQ(enc::ebreak(), 0x00100073u);
}

TEST(Encode, RoundTripsThroughDecoder) {
    using rv32::decode;
    using rv32::Op;
    EXPECT_EQ(decode(enc::sltu(3, 4, 5)).op, Op::SLTU);
    EXPECT_EQ(decode(enc::sra(3, 4, 5)).op, Op::SRA);
    EXPECT_EQ(decode(enc::xor_(3, 4, 5)).op, Op::XOR);
    EXPECT_EQ(decode(enc::or_(3, 4, 5)).op, Op::OR);
    EXPECT_EQ(decode(enc::and_(3, 4, 5)).op, Op::AND);
    EXPECT_EQ(decode(enc::sll(3, 4, 5)).op, Op::SLL);
    EXPECT_EQ(decode(enc::srl(3, 4, 5)).op, Op::SRL);
    EXPECT_EQ(decode(enc::slt(3, 4, 5)).op, Op::SLT);
    EXPECT_EQ(decode(enc::slti(3, 4, -9)).imm, -9);
    EXPECT_EQ(decode(enc::xori(3, 4, -9)).op, Op::XORI);
    EXPECT_EQ(decode(enc::ori(3, 4, 9)).op, Op::ORI);
    EXPECT_EQ(decode(enc::andi(3, 4, 9)).op, Op::ANDI);
    EXPECT_EQ(decode(enc::srli(3, 4, 7)).imm, 7);
    EXPECT_EQ(decode(enc::lb(3, -1, 4)).op, Op::LB);
    EXPECT_EQ(decode(enc::lh(3, -1, 4)).op, Op::LH);
    EXPECT_EQ(decode(enc::lhu(3, -1, 4)).op, Op::LHU);
    EXPECT_EQ(decode(enc::sb(3, -1, 4)).op, Op::SB);
    EXPECT_EQ(decode(enc::sh(3, -1, 4)).op, Op::SH);
    EXPECT_EQ(decode(enc::bltu(3, 4, -6)).imm, -6);
    EXPECT_EQ(decode(enc::bge(3, 4, 6)).op, Op::BGE);
}
