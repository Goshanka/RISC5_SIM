#include "RegisterFile.hpp"

#include <stdexcept>

namespace rv32 {

uint32_t RegisterFile::read(unsigned index) const {
    if (index >= kCount) {
        throw std::out_of_range("register index out of range");
    }
    return regs_[index];
}

void RegisterFile::write(unsigned index, uint32_t value) {
    if (index >= kCount) {
        throw std::out_of_range("register index out of range");
    }
    if (index != 0) {
        regs_[index] = value;
    }
}

}  // namespace rv32
