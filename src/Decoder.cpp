#include "Decoder.hpp"

namespace rv32 {

namespace {

// Opcode (биты 6..0).
constexpr uint32_t kLoad = 0b0000011;
constexpr uint32_t kMiscMem = 0b0001111;
constexpr uint32_t kOpImm = 0b0010011;
constexpr uint32_t kAuipc = 0b0010111;
constexpr uint32_t kStore = 0b0100011;
constexpr uint32_t kOp = 0b0110011;
constexpr uint32_t kLui = 0b0110111;
constexpr uint32_t kBranch = 0b1100011;
constexpr uint32_t kJalr = 0b1100111;
constexpr uint32_t kJal = 0b1101111;
constexpr uint32_t kSystem = 0b1110011;

// Расширяет знаком число, занимающее младшие `bits` бит.
int32_t signExtend(uint32_t value, unsigned bits) {
    const unsigned shift = 32 - bits;
    return static_cast<int32_t>(value << shift) >> shift;
}

uint32_t bits(uint32_t raw, unsigned hi, unsigned lo) {
    return (raw >> lo) & ((1u << (hi - lo + 1)) - 1);
}

int32_t immI(uint32_t raw) { return static_cast<int32_t>(raw) >> 20; }

int32_t immS(uint32_t raw) { return signExtend((bits(raw, 31, 25) << 5) | bits(raw, 11, 7), 12); }

int32_t immB(uint32_t raw) {
    const uint32_t v = (bits(raw, 31, 31) << 12) | (bits(raw, 7, 7) << 11) |
                       (bits(raw, 30, 25) << 5) | (bits(raw, 11, 8) << 1);
    return signExtend(v, 13);
}

int32_t immU(uint32_t raw) { return static_cast<int32_t>(raw & 0xFFFFF000u); }

int32_t immJ(uint32_t raw) {
    const uint32_t v = (bits(raw, 31, 31) << 20) | (bits(raw, 19, 12) << 12) |
                       (bits(raw, 20, 20) << 11) | (bits(raw, 30, 21) << 1);
    return signExtend(v, 21);
}

// Ветвления (opcode 1100011). Условие выбирается по funct3.
Op decodeBranch(uint32_t funct3) {
    switch (funct3) {
        case 0b000:
            return Op::BEQ;  // равно
        case 0b001:
            return Op::BNE;  // не равно
        case 0b100:
            return Op::BLT;  // меньше (со знаком)
        case 0b101:
            return Op::BGE;  // больше или равно (со знаком)
        case 0b110:
            return Op::BLTU;  // меньше (без знака)
        case 0b111:
            return Op::BGEU;  // больше или равно (без знака)
        default:
            return Op::ILLEGAL;  // funct3 = 010 и 011 не используются
    }
}

// Загрузки (opcode 0000011). Ширина и знаковость выбираются по funct3.
Op decodeLoad(uint32_t funct3) {
    switch (funct3) {
        case 0b000:
            return Op::LB;  // байт, расширение знаком
        case 0b001:
            return Op::LH;  // полуслово, расширение знаком
        case 0b010:
            return Op::LW;  // слово
        case 0b100:
            return Op::LBU;  // байт, расширение нулями
        case 0b101:
            return Op::LHU;  // полуслово, расширение нулями
        default:
            return Op::ILLEGAL;  // 011, 110, 111 (ld, lwu и др.) есть только в RV64
    }
}

// Сохранения (opcode 0100011). Ширина выбирается по funct3.
Op decodeStore(uint32_t funct3) {
    switch (funct3) {
        case 0b000:
            return Op::SB;  // байт
        case 0b001:
            return Op::SH;  // полуслово
        case 0b010:
            return Op::SW;  // слово
        default:
            return Op::ILLEGAL;  // 011 (sd) есть только в RV64
    }
}

// Арифметика с константой (opcode 0010011). Операция выбирается по funct3;
// для сдвигов дополнительно смотрим funct7 (верхние 7 бит поля константы).
Op decodeOpImm(uint32_t funct3, uint32_t funct7) {
    switch (funct3) {
        case 0b000:
            return Op::ADDI;  // сложение
        case 0b010:
            return Op::SLTI;  // меньше (со знаком) -> 0 или 1
        case 0b011:
            return Op::SLTIU;  // меньше (без знака) -> 0 или 1
        case 0b100:
            return Op::XORI;  // исключающее ИЛИ
        case 0b110:
            return Op::ORI;  // ИЛИ
        case 0b111:
            return Op::ANDI;  // И
        case 0b001:
            // Сдвиг влево. funct7 обязан быть 0, иначе это не RV32I.
            return funct7 == 0b0000000 ? Op::SLLI : Op::ILLEGAL;
        case 0b101:
            // Сдвиг вправо: funct7 различает логический и арифметический.
            if (funct7 == 0b0000000) return Op::SRLI;  // логический (старшие биты = 0)
            if (funct7 == 0b0100000) return Op::SRAI;  // арифметический (копирует знак)
            return Op::ILLEGAL;
        default:
            return Op::ILLEGAL;  // недостижимо: funct3 занимает 3 бита, все значения выше
    }
}

// Операции над двумя регистрами (opcode 0110011).
// Сначала funct7 отделяет обычные операции от sub/sra, потом funct3 выбирает конкретную.
// funct7 = 0000001 занимает расширение M (mul, div): оно не поддерживается.
Op decodeOp(uint32_t funct3, uint32_t funct7) {
    if (funct7 == 0b0000000) {
        switch (funct3) {
            case 0b000:
                return Op::ADD;  // сложение
            case 0b001:
                return Op::SLL;  // сдвиг влево
            case 0b010:
                return Op::SLT;  // меньше (со знаком)
            case 0b011:
                return Op::SLTU;  // меньше (без знака)
            case 0b100:
                return Op::XOR;  // исключающее ИЛИ
            case 0b101:
                return Op::SRL;  // логический сдвиг вправо
            case 0b110:
                return Op::OR;  // ИЛИ
            case 0b111:
                return Op::AND;  // И
            default:
                break;
        }
    } else if (funct7 == 0b0100000) {
        // Только две операции используют funct7 = 0100000.
        if (funct3 == 0b000) return Op::SUB;  // вычитание
        if (funct3 == 0b101) return Op::SRA;  // арифметический сдвиг вправо
    }
    return Op::ILLEGAL;
}

}  // namespace

Instruction decode(uint32_t raw) {
    Instruction in;
    in.raw = raw;

    const uint32_t opcode = bits(raw, 6, 0);
    const uint32_t funct3 = bits(raw, 14, 12);
    const uint32_t funct7 = bits(raw, 31, 25);
    const auto rd = static_cast<uint8_t>(bits(raw, 11, 7));
    const auto rs1 = static_cast<uint8_t>(bits(raw, 19, 15));
    const auto rs2 = static_cast<uint8_t>(bits(raw, 24, 20));

    // Главное ветвление: opcode (биты 6..0) определяет семейство команды и формат.
    // Для семейств, где операцию задаёт funct3/funct7, вызываем вспомогательные функции выше.
    // Если операция оказалась ILLEGAL, остальные поля остаются нулями.
    switch (opcode) {
        case kLui:  // lui rd, imm: rd = imm << 12 (формат U)
            in.op = Op::LUI;
            in.rd = rd;
            in.imm = immU(raw);
            break;
        case kAuipc:  // auipc rd, imm: rd = pc + (imm << 12) (формат U)
            in.op = Op::AUIPC;
            in.rd = rd;
            in.imm = immU(raw);
            break;
        case kJal:  // jal rd, offset: безусловный переход, rd = адрес возврата (формат J)
            in.op = Op::JAL;
            in.rd = rd;
            in.imm = immJ(raw);
            break;
        case kJalr:             // jalr rd, imm(rs1): переход по регистру (формат I)
            if (funct3 == 0) {  // для jalr funct3 всегда 0; иначе команда нелегальна
                in.op = Op::JALR;
                in.rd = rd;
                in.rs1 = rs1;
                in.imm = immI(raw);
            }
            break;
        case kBranch:  // beq, bne, blt, ...: условный переход (формат B, rd нет)
            in.op = decodeBranch(funct3);
            if (in.op != Op::ILLEGAL) {
                in.rs1 = rs1;
                in.rs2 = rs2;
                in.imm = immB(raw);
            }
            break;
        case kLoad:  // lb, lh, lw, lbu, lhu: чтение из памяти (формат I)
            in.op = decodeLoad(funct3);
            if (in.op != Op::ILLEGAL) {
                in.rd = rd;
                in.rs1 = rs1;
                in.imm = immI(raw);
            }
            break;
        case kStore:  // sb, sh, sw: запись в память (формат S, rd нет)
            in.op = decodeStore(funct3);
            if (in.op != Op::ILLEGAL) {
                in.rs1 = rs1;
                in.rs2 = rs2;
                in.imm = immS(raw);
            }
            break;
        case kOpImm:  // addi, andi, slli, ...: операция с константой (формат I)
            in.op = decodeOpImm(funct3, funct7);
            if (in.op != Op::ILLEGAL) {
                in.rd = rd;
                in.rs1 = rs1;
                // У сдвигов вместо 12-битной константы 5-битный shamt (биты 24..20, то есть rs2).
                const bool is_shift = in.op == Op::SLLI || in.op == Op::SRLI || in.op == Op::SRAI;
                in.imm = is_shift ? static_cast<int32_t>(rs2) : immI(raw);
            }
            break;
        case kOp:  // add, sub, and, ...: операция над двумя регистрами (формат R)
            in.op = decodeOp(funct3, funct7);
            if (in.op != Op::ILLEGAL) {
                in.rd = rd;
                in.rs1 = rs1;
                in.rs2 = rs2;
            }
            break;
        case kMiscMem:  // fence
            // Для однопоточного симулятора это nop. fence.i (funct3 = 1) не поддерживается.
            if (funct3 == 0) in.op = Op::FENCE;
            break;
        case kSystem:  // ecall, ebreak
            // Только эти две команды, и слово должно совпадать целиком.
            // CSR-команды (csrrw и др.) и mret не поддерживаются, остаются ILLEGAL.
            if (raw == 0x00000073u) in.op = Op::ECALL;
            if (raw == 0x00100073u) in.op = Op::EBREAK;
            break;
        default:  // неизвестный opcode: остаётся ILLEGAL
            break;
    }
    return in;
}

}  // namespace rv32
