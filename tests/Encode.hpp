#pragma once

// Мини-кодировщик команд RV32I для тестов: add(1, 2, 3) -> 32-битное слово.
// Порядок аргументов как в ассемблере: lw(rd, imm, rs1), sw(rs2, imm, rs1), beq(rs1, rs2, imm).
// Сам кодировщик проверен в test_encode.cpp по словам, посчитанным независимо.

#include <cstdint>

namespace enc {

constexpr uint32_t r(uint32_t f7, uint32_t rs2, uint32_t rs1, uint32_t f3, uint32_t rd,
                     uint32_t op) {
    return f7 << 25 | rs2 << 20 | rs1 << 15 | f3 << 12 | rd << 7 | op;
}

constexpr uint32_t i(int32_t imm, uint32_t rs1, uint32_t f3, uint32_t rd, uint32_t op) {
    return (static_cast<uint32_t>(imm) & 0xFFF) << 20 | rs1 << 15 | f3 << 12 | rd << 7 | op;
}

constexpr uint32_t s(int32_t imm, uint32_t rs2, uint32_t rs1, uint32_t f3, uint32_t op) {
    const uint32_t v = static_cast<uint32_t>(imm) & 0xFFF;
    return (v >> 5) << 25 | rs2 << 20 | rs1 << 15 | f3 << 12 | (v & 31) << 7 | op;
}

constexpr uint32_t b(int32_t imm, uint32_t rs2, uint32_t rs1, uint32_t f3, uint32_t op) {
    const uint32_t v = static_cast<uint32_t>(imm) & 0x1FFF;
    return (v >> 12 & 1) << 31 | (v >> 5 & 63) << 25 | rs2 << 20 | rs1 << 15 | f3 << 12 |
           (v >> 1 & 15) << 8 | (v >> 11 & 1) << 7 | op;
}

constexpr uint32_t u(uint32_t imm20, uint32_t rd, uint32_t op) {
    return (imm20 & 0xFFFFF) << 12 | rd << 7 | op;
}

constexpr uint32_t j(int32_t imm, uint32_t rd, uint32_t op) {
    const uint32_t v = static_cast<uint32_t>(imm) & 0x1FFFFF;
    return (v >> 20 & 1) << 31 | (v >> 1 & 0x3FF) << 21 | (v >> 11 & 1) << 20 |
           (v >> 12 & 0xFF) << 12 | rd << 7 | op;
}

// R
constexpr uint32_t add(uint32_t rd, uint32_t rs1, uint32_t rs2) {
    return r(0, rs2, rs1, 0, rd, 0x33);
}
constexpr uint32_t sub(uint32_t rd, uint32_t rs1, uint32_t rs2) {
    return r(0x20, rs2, rs1, 0, rd, 0x33);
}
constexpr uint32_t sll(uint32_t rd, uint32_t rs1, uint32_t rs2) {
    return r(0, rs2, rs1, 1, rd, 0x33);
}
constexpr uint32_t slt(uint32_t rd, uint32_t rs1, uint32_t rs2) {
    return r(0, rs2, rs1, 2, rd, 0x33);
}
constexpr uint32_t sltu(uint32_t rd, uint32_t rs1, uint32_t rs2) {
    return r(0, rs2, rs1, 3, rd, 0x33);
}
constexpr uint32_t xor_(uint32_t rd, uint32_t rs1, uint32_t rs2) {
    return r(0, rs2, rs1, 4, rd, 0x33);
}
constexpr uint32_t srl(uint32_t rd, uint32_t rs1, uint32_t rs2) {
    return r(0, rs2, rs1, 5, rd, 0x33);
}
constexpr uint32_t sra(uint32_t rd, uint32_t rs1, uint32_t rs2) {
    return r(0x20, rs2, rs1, 5, rd, 0x33);
}
constexpr uint32_t or_(uint32_t rd, uint32_t rs1, uint32_t rs2) {
    return r(0, rs2, rs1, 6, rd, 0x33);
}
constexpr uint32_t and_(uint32_t rd, uint32_t rs1, uint32_t rs2) {
    return r(0, rs2, rs1, 7, rd, 0x33);
}

// I: арифметика с константой
constexpr uint32_t addi(uint32_t rd, uint32_t rs1, int32_t imm) { return i(imm, rs1, 0, rd, 0x13); }
constexpr uint32_t slti(uint32_t rd, uint32_t rs1, int32_t imm) { return i(imm, rs1, 2, rd, 0x13); }
constexpr uint32_t sltiu(uint32_t rd, uint32_t rs1, int32_t imm) {
    return i(imm, rs1, 3, rd, 0x13);
}
constexpr uint32_t xori(uint32_t rd, uint32_t rs1, int32_t imm) { return i(imm, rs1, 4, rd, 0x13); }
constexpr uint32_t ori(uint32_t rd, uint32_t rs1, int32_t imm) { return i(imm, rs1, 6, rd, 0x13); }
constexpr uint32_t andi(uint32_t rd, uint32_t rs1, int32_t imm) { return i(imm, rs1, 7, rd, 0x13); }
constexpr uint32_t slli(uint32_t rd, uint32_t rs1, uint32_t sh) {
    return r(0, sh, rs1, 1, rd, 0x13);
}
constexpr uint32_t srli(uint32_t rd, uint32_t rs1, uint32_t sh) {
    return r(0, sh, rs1, 5, rd, 0x13);
}
constexpr uint32_t srai(uint32_t rd, uint32_t rs1, uint32_t sh) {
    return r(0x20, sh, rs1, 5, rd, 0x13);
}

// U
constexpr uint32_t lui(uint32_t rd, uint32_t imm20) { return u(imm20, rd, 0x37); }
constexpr uint32_t auipc(uint32_t rd, uint32_t imm20) { return u(imm20, rd, 0x17); }

// загрузки и сохранения
constexpr uint32_t lb(uint32_t rd, int32_t imm, uint32_t rs1) { return i(imm, rs1, 0, rd, 0x03); }
constexpr uint32_t lh(uint32_t rd, int32_t imm, uint32_t rs1) { return i(imm, rs1, 1, rd, 0x03); }
constexpr uint32_t lw(uint32_t rd, int32_t imm, uint32_t rs1) { return i(imm, rs1, 2, rd, 0x03); }
constexpr uint32_t lbu(uint32_t rd, int32_t imm, uint32_t rs1) { return i(imm, rs1, 4, rd, 0x03); }
constexpr uint32_t lhu(uint32_t rd, int32_t imm, uint32_t rs1) { return i(imm, rs1, 5, rd, 0x03); }
constexpr uint32_t sb(uint32_t rs2, int32_t imm, uint32_t rs1) { return s(imm, rs2, rs1, 0, 0x23); }
constexpr uint32_t sh(uint32_t rs2, int32_t imm, uint32_t rs1) { return s(imm, rs2, rs1, 1, 0x23); }
constexpr uint32_t sw(uint32_t rs2, int32_t imm, uint32_t rs1) { return s(imm, rs2, rs1, 2, 0x23); }

// переходы
constexpr uint32_t beq(uint32_t rs1, uint32_t rs2, int32_t imm) {
    return b(imm, rs2, rs1, 0, 0x63);
}
constexpr uint32_t bne(uint32_t rs1, uint32_t rs2, int32_t imm) {
    return b(imm, rs2, rs1, 1, 0x63);
}
constexpr uint32_t blt(uint32_t rs1, uint32_t rs2, int32_t imm) {
    return b(imm, rs2, rs1, 4, 0x63);
}
constexpr uint32_t bge(uint32_t rs1, uint32_t rs2, int32_t imm) {
    return b(imm, rs2, rs1, 5, 0x63);
}
constexpr uint32_t bltu(uint32_t rs1, uint32_t rs2, int32_t imm) {
    return b(imm, rs2, rs1, 6, 0x63);
}
constexpr uint32_t bgeu(uint32_t rs1, uint32_t rs2, int32_t imm) {
    return b(imm, rs2, rs1, 7, 0x63);
}
constexpr uint32_t jal(uint32_t rd, int32_t imm) { return j(imm, rd, 0x6F); }
constexpr uint32_t jalr(uint32_t rd, int32_t imm, uint32_t rs1) { return i(imm, rs1, 0, rd, 0x67); }

// system
constexpr uint32_t ecall() { return 0x00000073; }
constexpr uint32_t ebreak() { return 0x00100073; }

}  // namespace enc
