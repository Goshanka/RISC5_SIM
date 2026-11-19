#include "Cpu.hpp"

#include <algorithm>
#include <iomanip>
#include <iostream>
#include <optional>
#include <sstream>

#include "Alu.hpp"
#include "Disasm.hpp"

namespace rv32 {

namespace {

constexpr unsigned kRegA0 = 10;
constexpr unsigned kRegA1 = 11;
constexpr unsigned kRegA2 = 12;
constexpr unsigned kRegA7 = 17;

std::string hex32(uint32_t v) {
    std::ostringstream os;
    os << "0x" << std::hex << std::setfill('0') << std::setw(8) << v;
    return os.str();
}

CpuError makeError(const std::string& what, uint32_t pc, uint32_t raw) {
    return CpuError(what + " at pc=" + hex32(pc) + ", instr=" + hex32(raw), pc, raw);
}

CpuError makeFetchError(const std::string& what, uint32_t pc) {
    return CpuError(what + " at pc=" + hex32(pc), pc, 0);
}

std::string describe(const MemoryError& e) {
    return std::string(e.what()) + " (address " + hex32(e.addr()) + ", " +
           std::to_string(e.size()) + " bytes)";
}

// Второй операнд АЛУ — константа (addi, slli, ...) или регистр rs2 (add, sll, ...).
bool usesImmediate(Op op) {
    switch (op) {
        case Op::ADDI:
        case Op::SLTI:
        case Op::SLTIU:
        case Op::XORI:
        case Op::ORI:
        case Op::ANDI:
        case Op::SLLI:
        case Op::SRLI:
        case Op::SRAI:
            return true;
        default:
            return false;
    }
}

}  // namespace

Cpu::Cpu(Memory& memory, uint32_t entry_pc) : Cpu(memory, entry_pc, std::cout, std::cerr) {}

Cpu::Cpu(Memory& memory, uint32_t entry_pc, std::ostream& out, std::ostream& err,
         std::ostream* trace)
    : memory_(memory), out_(out), err_(err), trace_(trace), pc_(entry_pc) {}

Cpu::Status Cpu::step() {
    if (halted_) {
        return Status::Halted;
    }

    // fetch: чтение команды по адресу pc. Выход за память или невыровненный pc — ошибка.
    uint32_t raw = 0;
    try {
        raw = memory_.read32(pc_);
    } catch (const MemoryError& e) {
        throw makeFetchError("instruction fetch failed: " + describe(e), pc_);
    }

    // decode + execute
    const Instruction in = decode(raw);
    const uint32_t instruction_pc = pc_;
    std::optional<RegisterFile> before;
    if (trace_) {
        before.emplace(regs_);
    }
    try {
        execute(in);
    } catch (const MemoryError& e) {
        throw makeError("data access failed: " + describe(e), pc_, raw);
    }

    ++retired_;
    if (trace_) {
        std::string line = "pc=" + hex32(instruction_pc) + " instr=" + hex32(raw) + " " +
                           disassemble(in, instruction_pc);
        for (unsigned i = 1; i < RegisterFile::kCount; ++i) {
            if (before->read(i) != regs_.read(i)) {
                line += " x" + std::to_string(i) + "=" + hex32(regs_.read(i));
            }
        }
        *trace_ << line << '\n';
    }
    return halted_ ? Status::Halted : Status::Running;
}

Cpu::Status Cpu::run(uint64_t max_instructions) {
    uint64_t executed = 0;
    while (!halted_) {
        if (max_instructions != 0 && executed >= max_instructions) {
            return Status::Running;
        }
        step();
        ++executed;
    }
    return Status::Halted;
}

void Cpu::execute(const Instruction& in) {
    const uint32_t a = regs_.read(in.rs1);
    const uint32_t b = regs_.read(in.rs2);
    const uint32_t imm = static_cast<uint32_t>(in.imm);
    uint32_t next_pc = pc_ + 4;

    // Без поддержки сжатых команд цель перехода обязана быть кратна 4.
    // Проверка идёт до записи в rd, чтобы упавшая команда не оставила следов.
    auto checkTarget = [&](uint32_t target) {
        if (target & 3u) {
            throw makeError("instruction address misaligned (target " + hex32(target) + ")", pc_,
                            in.raw);
        }
    };

    switch (in.op) {
        case Op::LUI:
            regs_.write(in.rd, imm);
            break;
        case Op::AUIPC:
            regs_.write(in.rd, pc_ + imm);
            break;

        case Op::JAL: {
            const uint32_t target = pc_ + imm;
            checkTarget(target);
            regs_.write(in.rd, pc_ + 4);  // адрес возврата
            next_pc = target;
            break;
        }
        case Op::JALR: {
            // a прочитан до записи в rd, поэтому случай rd == rs1 работает верно.
            const uint32_t target = (a + imm) & ~1u;  // младший бит обнуляется по спецификации
            checkTarget(target);
            regs_.write(in.rd, pc_ + 4);
            next_pc = target;
            break;
        }

        case Op::BEQ:
        case Op::BNE:
        case Op::BLT:
        case Op::BGE:
        case Op::BLTU:
        case Op::BGEU:
            if (branchTaken(in.op, a, b)) {
                const uint32_t target = pc_ + imm;
                checkTarget(target);
                next_pc = target;
            }
            break;

        // Загрузки: адрес = rs1 + imm. Значение читается до записи в rd.
        case Op::LB:
            regs_.write(in.rd, static_cast<uint32_t>(static_cast<int32_t>(
                                   static_cast<int8_t>(memory_.read8(alu(AluOp::ADD, a, imm))))));
            break;
        case Op::LH:
            regs_.write(in.rd, static_cast<uint32_t>(static_cast<int32_t>(
                                   static_cast<int16_t>(memory_.read16(alu(AluOp::ADD, a, imm))))));
            break;
        case Op::LW:
            regs_.write(in.rd, memory_.read32(alu(AluOp::ADD, a, imm)));
            break;
        case Op::LBU:
            regs_.write(in.rd, memory_.read8(alu(AluOp::ADD, a, imm)));
            break;
        case Op::LHU:
            regs_.write(in.rd, memory_.read16(alu(AluOp::ADD, a, imm)));
            break;

        // Сохранения: адрес = rs1 + imm, данные из rs2 (берутся младшие 8/16/32 бита).
        case Op::SB:
            memory_.write8(alu(AluOp::ADD, a, imm), static_cast<uint8_t>(b));
            break;
        case Op::SH:
            memory_.write16(alu(AluOp::ADD, a, imm), static_cast<uint16_t>(b));
            break;
        case Op::SW:
            memory_.write32(alu(AluOp::ADD, a, imm), b);
            break;

        // Арифметика и логика: всю работу делает АЛУ.
        case Op::ADDI:
        case Op::SLTI:
        case Op::SLTIU:
        case Op::XORI:
        case Op::ORI:
        case Op::ANDI:
        case Op::SLLI:
        case Op::SRLI:
        case Op::SRAI:
        case Op::ADD:
        case Op::SUB:
        case Op::SLL:
        case Op::SLT:
        case Op::SLTU:
        case Op::XOR:
        case Op::SRL:
        case Op::SRA:
        case Op::OR:
        case Op::AND:
            regs_.write(in.rd, alu(aluOpFor(in.op), a, usesImmediate(in.op) ? imm : b));
            break;

        case Op::FENCE:  // в однопоточном симуляторе — nop
            break;

        case Op::EBREAK:  // останов; pc остаётся на самой команде
            halted_ = true;
            exit_code_ = 0;
            return;

        case Op::ECALL:
            syscall(in);
            if (halted_) {
                return;
            }
            break;

        case Op::ILLEGAL:
            throw makeError("illegal instruction", pc_, in.raw);
    }

    pc_ = next_pc;
}

void Cpu::syscall(const Instruction& in) {
    const uint32_t number = regs_.read(kRegA7);
    const uint32_t arg = regs_.read(kRegA0);
    switch (number) {
        case 1:  // print_int
            out_ << std::to_string(static_cast<int32_t>(arg));
            break;
        case 4: {                // print_string
            memory_.read8(arg);  // Диагностика адреса, если первый байт вне памяти.
            const auto bytes = memory_.readBytes(arg, memory_.size() - (arg - memory_.base()));
            const auto end = std::find(bytes.begin(), bytes.end(), uint8_t{0});
            if (end == bytes.end()) {
                throw makeError("unterminated string at address " + hex32(arg), pc_, in.raw);
            }
            out_.write(reinterpret_cast<const char*>(bytes.data()), end - bytes.begin());
            break;
        }
        case 11:  // print_char
            out_.put(static_cast<char>(arg & 0xFFu));
            break;
        case 64: {  // write
            if (arg != 1 && arg != 2) {
                regs_.write(kRegA0, static_cast<uint32_t>(-9));  // -EBADF
                break;
            }
            std::ostream& stream = arg == 1 ? out_ : err_;
            const auto bytes = memory_.readBytes(regs_.read(kRegA1), regs_.read(kRegA2));
            if (!bytes.empty()) {
                stream.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
            }
            if (!stream) {
                throw makeError("write failed", pc_, in.raw);
            }
            regs_.write(kRegA0, static_cast<uint32_t>(bytes.size()));
            break;
        }
        case 93:  // exit
            halted_ = true;
            exit_code_ = static_cast<int32_t>(arg);
            break;
        default:
            throw makeError("unsupported ecall " + std::to_string(number), pc_, in.raw);
    }
}

}  // namespace rv32
