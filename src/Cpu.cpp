#include "Cpu.hpp"

#include <iostream>

#include "Execution.hpp"

namespace rv32 {

Cpu::Cpu(Memory& memory, uint32_t entry_pc) : Cpu(memory, entry_pc, std::cout, std::cerr) {}

Cpu::Cpu(Memory& memory, uint32_t entry_pc, std::ostream& out, std::ostream& err,
         std::ostream* trace)
    : memory_(memory), out_(out), err_(err), trace_(trace), pc_(entry_pc) {}

Cpu::Status Cpu::step() {
    if (halted_) {
        return Status::Halted;
    }

    const uint32_t instruction_pc = pc_;
    const Instruction in = decode(fetchWord(memory_, instruction_pc));
    auto result = evaluate(in, instruction_pc, regs_.read(in.rs1), regs_.read(in.rs2));
    readLoad(memory_, in, instruction_pc, result);
    std::optional<RegisterFile> before;
    if (trace_) {
        before.emplace(regs_);
    }
    if (const auto exit =
            commitInstruction(memory_, regs_, in, instruction_pc, result, out_, err_)) {
        halted_ = true;
        exit_code_ = *exit;
    } else {
        pc_ = result.next_pc;
    }
    ++retired_;
    if (trace_) {
        traceInstruction(*trace_, in, instruction_pc, *before, regs_);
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

}  // namespace rv32
