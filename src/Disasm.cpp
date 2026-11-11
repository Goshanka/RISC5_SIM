#include "Disasm.hpp"

#include <cstdio>
#include <ostream>

#include "RegisterFile.hpp"

namespace rv32 {

namespace {

std::string reg(unsigned r) { return abiName(r); }

std::string hex(uint32_t v) {
    char buf[16];
    std::snprintf(buf, sizeof buf, "%x", v);
    return buf;
}

std::string mnemonic(Op op) {
    switch (op) {
        case Op::LUI:
            return "lui";
        case Op::AUIPC:
            return "auipc";
        case Op::JAL:
            return "jal";
        case Op::JALR:
            return "jalr";
        case Op::BEQ:
            return "beq";
        case Op::BNE:
            return "bne";
        case Op::BLT:
            return "blt";
        case Op::BGE:
            return "bge";
        case Op::BLTU:
            return "bltu";
        case Op::BGEU:
            return "bgeu";
        case Op::LB:
            return "lb";
        case Op::LH:
            return "lh";
        case Op::LW:
            return "lw";
        case Op::LBU:
            return "lbu";
        case Op::LHU:
            return "lhu";
        case Op::SB:
            return "sb";
        case Op::SH:
            return "sh";
        case Op::SW:
            return "sw";
        case Op::ADDI:
            return "addi";
        case Op::SLTI:
            return "slti";
        case Op::SLTIU:
            return "sltiu";
        case Op::XORI:
            return "xori";
        case Op::ORI:
            return "ori";
        case Op::ANDI:
            return "andi";
        case Op::SLLI:
            return "slli";
        case Op::SRLI:
            return "srli";
        case Op::SRAI:
            return "srai";
        case Op::ADD:
            return "add";
        case Op::SUB:
            return "sub";
        case Op::SLL:
            return "sll";
        case Op::SLT:
            return "slt";
        case Op::SLTU:
            return "sltu";
        case Op::XOR:
            return "xor";
        case Op::SRL:
            return "srl";
        case Op::SRA:
            return "sra";
        case Op::OR:
            return "or";
        case Op::AND:
            return "and";
        case Op::FENCE:
            return "fence";
        case Op::ECALL:
            return "ecall";
        case Op::EBREAK:
            return "ebreak";
        case Op::ILLEGAL:
            return ".word";
    }
    return "?";
}

// Набор устройств из 4 бит pred/succ команды fence: "iorw", "rw", ...
std::string fenceSet(uint32_t bits) {
    std::string s;
    if (bits & 8) s += 'i';
    if (bits & 4) s += 'o';
    if (bits & 2) s += 'r';
    if (bits & 1) s += 'w';
    return s.empty() ? "0" : s;
}

std::string fence(uint32_t raw) {
    const uint32_t fm = raw >> 28;
    const uint32_t pred = raw >> 24 & 0xF;
    const uint32_t succ = raw >> 20 & 0xF;
    if (fm == 8 && pred == 3 && succ == 3) return "fence.tso";
    if (pred == 0xF && succ == 0xF) return "fence";
    return "fence\t" + fenceSet(pred) + "," + fenceSet(succ);
}

std::string op3(const std::string& m, const std::string& a, const std::string& b,
                const std::string& c) {
    return m + "\t" + a + "," + b + "," + c;
}

std::string op2(const std::string& m, const std::string& a, const std::string& b) {
    return m + "\t" + a + "," + b;
}

}  // namespace

std::string disassemble(const Instruction& in, uint32_t pc) {
    const std::string m = mnemonic(in.op);
    const std::string rd = reg(in.rd);
    const std::string rs1 = reg(in.rs1);
    const std::string rs2 = reg(in.rs2);
    const std::string imm = std::to_string(in.imm);
    const std::string target = hex(pc + static_cast<uint32_t>(in.imm));
    // Адресная форма "imm(rs1)" у загрузок, сохранений и jalr.
    const std::string mem = imm + "(" + rs1 + ")";

    switch (in.op) {
        case Op::LUI:
        case Op::AUIPC:
            return op2(m, rd, "0x" + hex(static_cast<uint32_t>(in.imm) >> 12));

        case Op::JAL:
            if (in.rd == 0) return "j\t" + target;
            if (in.rd == 1) return "jal\t" + target;
            return op2(m, rd, target);

        case Op::JALR:
            if (in.rd == 0 && in.rs1 == 1 && in.imm == 0) return "ret";
            if (in.rd == 0) return "jr\t" + (in.imm == 0 ? rs1 : mem);
            if (in.rd == 1) return "jalr\t" + (in.imm == 0 ? rs1 : mem);
            return op2(m, rd, mem);

        // Сравнение с нулём objdump показывает псевдонимами. bgt/ble (обмен операндов)
        // он не использует, кроме случаев с x0: blt x0,a -> bgtz a, bge x0,a -> blez a.
        case Op::BEQ:
            if (in.rs2 == 0) return op2("beqz", rs1, target);
            break;
        case Op::BNE:
            if (in.rs2 == 0) return op2("bnez", rs1, target);
            break;
        case Op::BLT:
            if (in.rs2 == 0) return op2("bltz", rs1, target);
            if (in.rs1 == 0) return op2("bgtz", rs2, target);
            break;
        case Op::BGE:
            if (in.rs2 == 0) return op2("bgez", rs1, target);
            if (in.rs1 == 0) return op2("blez", rs2, target);
            break;
        case Op::BLTU:
        case Op::BGEU:
            break;

        case Op::LB:
        case Op::LH:
        case Op::LW:
        case Op::LBU:
        case Op::LHU:
            return op2(m, rd, mem);
        case Op::SB:
        case Op::SH:
        case Op::SW:
            return op2(m, rs2, mem);

        case Op::ADDI:
            if (in.rd == 0 && in.rs1 == 0 && in.imm == 0) return "nop";
            if (in.rs1 == 0 && in.rd != 0) return op2("li", rd, imm);
            if (in.imm == 0 && in.rd != 0) return op2("mv", rd, rs1);
            return op3(m, rd, rs1, imm);
        case Op::SLTIU:
            if (in.imm == 1) return op2("seqz", rd, rs1);
            return op3(m, rd, rs1, imm);
        case Op::XORI:
            if (in.imm == -1) return op2("not", rd, rs1);
            return op3(m, rd, rs1, imm);
        case Op::SLTI:
        case Op::ORI:
        case Op::ANDI:
            return op3(m, rd, rs1, imm);
        case Op::SLLI:
        case Op::SRLI:
        case Op::SRAI:
            return op3(m, rd, rs1, "0x" + hex(static_cast<uint32_t>(in.imm)));

        case Op::SUB:
            if (in.rs1 == 0) return op2("neg", rd, rs2);
            return op3(m, rd, rs1, rs2);
        case Op::SLT:
            if (in.rs2 == 0) return op2("sltz", rd, rs1);
            if (in.rs1 == 0) return op2("sgtz", rd, rs2);
            return op3(m, rd, rs1, rs2);
        case Op::SLTU:
            if (in.rs1 == 0) return op2("snez", rd, rs2);
            return op3(m, rd, rs1, rs2);
        case Op::ADD:
        case Op::SLL:
        case Op::XOR:
        case Op::SRL:
        case Op::SRA:
        case Op::OR:
        case Op::AND:
            return op3(m, rd, rs1, rs2);

        case Op::FENCE:
            return fence(in.raw);
        case Op::ECALL:
        case Op::EBREAK:
            return m;
        case Op::ILLEGAL: {
            char buf[16];
            std::snprintf(buf, sizeof buf, "0x%08x", in.raw);
            return m + "\t" + buf;
        }
    }
    // Ветвления без псевдонима.
    return op3(m, rs1, rs2, target);
}

void disassembleRange(std::ostream& out, const Memory& memory, uint32_t addr, size_t size) {
    for (size_t off = 0; off + 4 <= size; off += 4) {
        const uint32_t pc = addr + static_cast<uint32_t>(off);
        const uint32_t raw = memory.read32(pc);
        char prefix[40];
        std::snprintf(prefix, sizeof prefix, "%4x:\t%08x          \t", pc, raw);
        out << prefix << disassemble(decode(raw), pc) << '\n';
    }
}

}  // namespace rv32
