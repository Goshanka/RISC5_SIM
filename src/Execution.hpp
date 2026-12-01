#pragma once

#include <iosfwd>
#include <optional>

#include "Decoder.hpp"
#include "Memory.hpp"
#include "RegisterFile.hpp"

namespace rv32 {

struct ExecutionResult {
    uint32_t next_pc;
    uint32_t address = 0;
    uint32_t value = 0;
    bool taken = false;
};

uint32_t fetchWord(const Memory& memory, uint32_t pc);
bool isLoad(Op op);
bool isStore(Op op);
bool isControlTransfer(Op op);
ExecutionResult evaluate(const Instruction& in, uint32_t pc, uint32_t a, uint32_t b);
void readLoad(const Memory& memory, const Instruction& in, uint32_t pc, ExecutionResult& result);
std::optional<int> commitInstruction(Memory& memory, RegisterFile& regs, const Instruction& in,
                                     uint32_t pc, const ExecutionResult& result, std::ostream& out,
                                     std::ostream& err);
void traceInstruction(std::ostream& trace, const Instruction& in, uint32_t pc,
                      const RegisterFile& before, const RegisterFile& after);

}  // namespace rv32
