#pragma once

#include <cstdint>

namespace rv32 {

enum class Op : uint8_t {
    // U / J
    LUI,
    AUIPC,
    JAL,
    // I: jump
    JALR,
    // B
    BEQ,
    BNE,
    BLT,
    BGE,
    BLTU,
    BGEU,
    // I: loads
    LB,
    LH,
    LW,
    LBU,
    LHU,
    // S
    SB,
    SH,
    SW,
    // I: arithmetic with immediate
    ADDI,
    SLTI,
    SLTIU,
    XORI,
    ORI,
    ANDI,
    SLLI,
    SRLI,
    SRAI,
    // R
    ADD,
    SUB,
    SLL,
    SLT,
    SLTU,
    XOR,
    SRL,
    SRA,
    OR,
    AND,
    // system
    FENCE,
    ECALL,
    EBREAK,
    // Не RV32I. Декодер не бросает исключений: ошибка возникает при выполнении,
    // иначе конвейер падал бы на команде, которая выбрана по неверному пути.
    ILLEGAL,
};

// Результат декодирования. Поля, которых нет в формате команды, равны 0.
struct Instruction {
    Op op = Op::ILLEGAL;
    uint8_t rd = 0;
    uint8_t rs1 = 0;
    uint8_t rs2 = 0;
    // Константа со знаком, уже расширенная до 32 бит.
    // Для LUI/AUIPC это imm[31:12] << 12. Для сдвигов (SLLI/SRLI/SRAI) это shamt.
    int32_t imm = 0;
    uint32_t raw = 0;
};

Instruction decode(uint32_t raw);

}  // namespace rv32
