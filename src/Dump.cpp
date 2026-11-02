#include "Dump.hpp"

#include <iomanip>
#include <ostream>

namespace rv32 {

void dumpRegisters(std::ostream& out, const RegisterFile& regs, uint32_t pc) {
    const auto flags = out.flags();
    const auto fill = out.fill();

    out << "pc = 0x" << std::hex << std::setfill('0') << std::setw(8) << pc << '\n';
    for (unsigned i = 0; i < RegisterFile::kCount; ++i) {
        out << 'x' << std::dec << std::setfill(' ') << std::left << std::setw(2) << i << ' '
            << std::setw(4) << abiName(i) << " 0x" << std::hex << std::right << std::setfill('0')
            << std::setw(8) << regs.read(i);
        out << (i % 4 == 3 ? '\n' : ' ');
        if (i % 4 != 3) {
            out << ' ';
        }
    }

    out.flags(flags);
    out.fill(fill);
}

}  // namespace rv32
