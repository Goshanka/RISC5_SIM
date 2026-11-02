#include "Alu.hpp"

namespace rv32 {

uint32_t alu(AluOp op, uint32_t a, uint32_t b) {
    // Число сдвига: только 5 младших бит. Сдвиг на 32 и больше в C++ был бы неопределённым.
    const unsigned shamt = b & 31u;

    switch (op) {
        case AluOp::ADD:
            return a + b;  // для uint32_t переполнение определено: результат по модулю 2^32
        case AluOp::SUB:
            return a - b;
        case AluOp::SLL:
            return a << shamt;
        case AluOp::SLT:  // сравнение со знаком
            return static_cast<int32_t>(a) < static_cast<int32_t>(b) ? 1u : 0u;
        case AluOp::SLTU:  // сравнение без знака
            return a < b ? 1u : 0u;
        case AluOp::XOR:
            return a ^ b;
        case AluOp::SRL:  // логический сдвиг: слева заполняется нулями
            return a >> shamt;
        case AluOp::SRA:  // арифметический сдвиг: слева копируется знаковый бит
            return static_cast<uint32_t>(static_cast<int32_t>(a) >> shamt);
        case AluOp::OR:
            return a | b;
        case AluOp::AND:
            return a & b;
    }
    return 0;  // недостижимо; нужно, чтобы компилятор не предупреждал об отсутствии return
}

AluOp aluOpFor(Op op) {
    switch (op) {
        case Op::SUB:
            return AluOp::SUB;
        case Op::SLL:
        case Op::SLLI:
            return AluOp::SLL;
        case Op::SLT:
        case Op::SLTI:
            return AluOp::SLT;
        case Op::SLTU:
        case Op::SLTIU:
            return AluOp::SLTU;
        case Op::XOR:
        case Op::XORI:
            return AluOp::XOR;
        case Op::SRL:
        case Op::SRLI:
            return AluOp::SRL;
        case Op::SRA:
        case Op::SRAI:
            return AluOp::SRA;
        case Op::OR:
        case Op::ORI:
            return AluOp::OR;
        case Op::AND:
        case Op::ANDI:
            return AluOp::AND;
        default:  // add, addi и все команды, которым АЛУ нужно только для сложения адреса
            return AluOp::ADD;
    }
}

bool branchTaken(Op op, uint32_t a, uint32_t b) {
    switch (op) {
        case Op::BEQ:
            return a == b;
        case Op::BNE:
            return a != b;
        case Op::BLT:
            return static_cast<int32_t>(a) < static_cast<int32_t>(b);
        case Op::BGE:
            return static_cast<int32_t>(a) >= static_cast<int32_t>(b);
        case Op::BLTU:
            return a < b;
        case Op::BGEU:
            return a >= b;
        default:
            return false;
    }
}

}  // namespace rv32
