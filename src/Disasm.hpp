#pragma once

#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <string>

#include "Decoder.hpp"
#include "Memory.hpp"

namespace rv32 {

// Текст команды в формате objdump -d: ABI-имена регистров и псевдонимы (li, mv, ret, bnez...).
// pc нужен, чтобы вывести абсолютный адрес цели перехода, как objdump: "jal 74", без "0x".
// Метки ("<f>") и комментарии ("# ...") objdump берёт из ELF, здесь их нет.
std::string disassemble(const Instruction& in, uint32_t pc);

// Листинг size байт памяти начиная с addr, по строке на команду, в раскладке objdump -d:
// "   0:\t00300293          \tli\tt0,3". Неполное слово в конце не печатается.
void disassembleRange(std::ostream& out, const Memory& memory, uint32_t addr, size_t size);

}  // namespace rv32
