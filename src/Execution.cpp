#include "Execution.hpp"

#include <algorithm>
#include <iomanip>
#include <ostream>
#include <sstream>

#include "Alu.hpp"
#include "Cpu.hpp"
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

std::optional<int> systemCall(const Instruction& in, uint32_t pc, RegisterFile& regs,
                              Memory& memory, std::ostream& out, std::ostream& err) try {
    const uint32_t number = regs.read(kRegA7);
    const uint32_t arg = regs.read(kRegA0);
    switch (number) {
        case 1:  // print_int
            out << std::to_string(static_cast<int32_t>(arg));
            break;
        case 4: {               // print_string
            memory.read8(arg);  // Диагностика адреса, если первый байт вне памяти.
            const auto bytes = memory.readBytes(arg, memory.size() - (arg - memory.base()));
            const auto end = std::find(bytes.begin(), bytes.end(), uint8_t{0});
            if (end == bytes.end()) {
                throw makeError("unterminated string at address " + hex32(arg), pc, in.raw);
            }
            out.write(reinterpret_cast<const char*>(bytes.data()), end - bytes.begin());
            break;
        }
        case 11:  // print_char
            out.put(static_cast<char>(arg & 0xFFu));
            break;
        case 64: {  // write
            if (arg != 1 && arg != 2) {
                regs.write(kRegA0, static_cast<uint32_t>(-9));  // -EBADF
                break;
            }
            std::ostream& stream = arg == 1 ? out : err;
            const auto bytes = memory.readBytes(regs.read(kRegA1), regs.read(kRegA2));
            if (!bytes.empty()) {
                stream.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
            }
            if (!stream) {
                throw makeError("write failed", pc, in.raw);
            }
            regs.write(kRegA0, static_cast<uint32_t>(bytes.size()));
            break;
        }
        case 93:  // exit
            return static_cast<int32_t>(arg);
        default:
            throw makeError("unsupported ecall " + std::to_string(number), pc, in.raw);
    }
    return std::nullopt;
} catch (const MemoryError& e) {
    throw makeError("data access failed: " + describe(e), pc, in.raw);
}

}  // namespace

uint32_t fetchWord(const Memory& memory, uint32_t pc) try {
    return memory.read32(pc);
} catch (const MemoryError& e) {
    throw makeFetchError("instruction fetch failed: " + describe(e), pc);
}

bool isLoad(Op op) {
    return op == Op::LB || op == Op::LH || op == Op::LW || op == Op::LBU || op == Op::LHU;
}

bool isStore(Op op) { return op == Op::SB || op == Op::SH || op == Op::SW; }

bool isControlTransfer(Op op) {
    return op == Op::JAL || op == Op::JALR || (op >= Op::BEQ && op <= Op::BGEU);
}

ExecutionResult evaluate(const Instruction& in, uint32_t pc, uint32_t a, uint32_t b) {
    const uint32_t imm = static_cast<uint32_t>(in.imm);
    ExecutionResult result{.next_pc = pc + 4};

    switch (in.op) {
        case Op::LUI:
            result.value = imm;
            break;
        case Op::AUIPC:
            result.value = pc + imm;
            break;
        case Op::JAL:
            result.value = pc + 4;
            result.next_pc = pc + imm;
            result.taken = true;
            break;
        case Op::JALR:
            result.value = pc + 4;
            result.next_pc = (a + imm) & ~1u;
            result.taken = true;
            break;
        case Op::BEQ:
        case Op::BNE:
        case Op::BLT:
        case Op::BGE:
        case Op::BLTU:
        case Op::BGEU:
            if (branchTaken(in.op, a, b)) {
                result.next_pc = pc + imm;
                result.taken = true;
            }
            break;
        case Op::LB:
        case Op::LH:
        case Op::LW:
        case Op::LBU:
        case Op::LHU:
        case Op::SB:
        case Op::SH:
        case Op::SW:
            result.address = a + imm;
            result.value = b;
            break;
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
            result.value = alu(aluOpFor(in.op), a, usesImmediate(in.op) ? imm : b);
            break;
        case Op::FENCE:
        case Op::EBREAK:
        case Op::ECALL:
            break;
        case Op::ILLEGAL:
            throw makeError("illegal instruction", pc, in.raw);
    }

    // RV32I без сжатых команд требует выравнивания цели перехода на 4 байта.
    if (result.taken && (result.next_pc & 3u)) {
        throw makeError("instruction address misaligned (target " + hex32(result.next_pc) + ")", pc,
                        in.raw);
    }
    return result;
}

void readLoad(const Memory& memory, const Instruction& in, uint32_t pc,
              ExecutionResult& result) try {
    const uint32_t address = result.address;
    switch (in.op) {
        case Op::LB:
            result.value = static_cast<uint32_t>(static_cast<int8_t>(memory.read8(address)));
            break;
        case Op::LH:
            result.value = static_cast<uint32_t>(static_cast<int16_t>(memory.read16(address)));
            break;
        case Op::LW:
            result.value = memory.read32(address);
            break;
        case Op::LBU:
            result.value = memory.read8(address);
            break;
        case Op::LHU:
            result.value = memory.read16(address);
            break;
        default:
            break;
    }
} catch (const MemoryError& e) {
    throw makeError("data access failed: " + describe(e), pc, in.raw);
}

void writeStore(Memory& memory, const Instruction& in, uint32_t pc,
                const ExecutionResult& result) try {
    switch (in.op) {
        case Op::SB:
            memory.write8(result.address, static_cast<uint8_t>(result.value));
            break;
        case Op::SH:
            memory.write16(result.address, static_cast<uint16_t>(result.value));
            break;
        case Op::SW:
            memory.write32(result.address, result.value);
            break;
        default:
            break;
    }
} catch (const MemoryError& e) {
    throw makeError("data access failed: " + describe(e), pc, in.raw);
}

std::optional<int> commitInstruction(Memory& memory, RegisterFile& regs, const Instruction& in,
                                     uint32_t pc, const ExecutionResult& result, std::ostream& out,
                                     std::ostream& err) {
    if (in.op == Op::ECALL) {
        return systemCall(in, pc, regs, memory, out, err);
    }
    if (in.op == Op::EBREAK) {
        return 0;
    }
    writeStore(memory, in, pc, result);
    regs.write(in.rd, result.value);
    return std::nullopt;
}

void traceInstruction(std::ostream& trace, const Instruction& in, uint32_t pc,
                      const RegisterFile& before, const RegisterFile& after) {
    std::string line = "pc=" + hex32(pc) + " instr=" + hex32(in.raw) + " " + disassemble(in, pc);
    for (unsigned i = 1; i < RegisterFile::kCount; ++i) {
        if (before.read(i) != after.read(i)) {
            line += " x" + std::to_string(i) + "=" + hex32(after.read(i));
        }
    }
    trace << line << '\n';
}

}  // namespace rv32
