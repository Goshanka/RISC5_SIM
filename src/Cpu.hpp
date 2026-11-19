#pragma once

#include <cstdint>
#include <iosfwd>
#include <stdexcept>
#include <string>

#include "Decoder.hpp"
#include "Memory.hpp"
#include "RegisterFile.hpp"

namespace rv32 {

// Ошибка выполнения: нелегальная команда, обращение мимо памяти, невыровненный переход и т. д.
// Сообщение уже содержит адрес и значение команды (FR-6).
class CpuError : public std::runtime_error {
public:
    CpuError(const std::string& what, uint32_t pc, uint32_t raw)
        : std::runtime_error(what), pc_(pc), raw_(raw) {}

    uint32_t pc() const { return pc_; }
    uint32_t raw() const { return raw_; }  // 0, если сбой произошёл при выборке команды

private:
    uint32_t pc_;
    uint32_t raw_;
};

// Функциональный режим: команды выполняются по одной, без модели тактов.
class Cpu {
public:
    enum class Status { Running, Halted };

    Cpu(Memory& memory, uint32_t entry_pc);
    Cpu(Memory& memory, uint32_t entry_pc, std::ostream& out, std::ostream& err,
        std::ostream* trace = nullptr);

    // Выполняет одну команду. После останова ничего не делает.
    // При ошибке бросает CpuError; pc и регистры остаются такими, какими были до команды.
    Status step();

    // Выполняет команды до останова или до max_instructions штук (0 = без ограничения).
    Status run(uint64_t max_instructions = 0);

    bool halted() const { return halted_; }
    int exitCode() const { return exit_code_; }
    uint32_t pc() const { return pc_; }
    uint64_t instructionsRetired() const { return retired_; }

    RegisterFile& regs() { return regs_; }
    const RegisterFile& regs() const { return regs_; }

private:
    void execute(const Instruction& in);
    void syscall(const Instruction& in);

    Memory& memory_;
    std::ostream& out_;
    std::ostream& err_;
    std::ostream* trace_;
    RegisterFile regs_;
    uint32_t pc_;
    uint64_t retired_ = 0;
    bool halted_ = false;
    int exit_code_ = 0;
};

}  // namespace rv32
