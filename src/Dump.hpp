#pragma once

#include <cstdint>
#include <iosfwd>

#include "RegisterFile.hpp"

namespace rv32 {

// Печатает pc и все 32 регистра: номер, ABI-имя, значение в hex. По четыре регистра в строке.
void dumpRegisters(std::ostream& out, const RegisterFile& regs, uint32_t pc);

}  // namespace rv32
