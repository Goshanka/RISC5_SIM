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

const char* abiName(unsigned index) {
    static constexpr const char* kNames[RegisterFile::kCount] = {
        "zero", "ra", "sp", "gp", "tp",  "t0",  "t1", "t2", "s0", "s1", "a0",
        "a1",   "a2", "a3", "a4", "a5",  "a6",  "a7", "s2", "s3", "s4", "s5",
        "s6",   "s7", "s8", "s9", "s10", "s11", "t3", "t4", "t5", "t6"};
    if (index >= RegisterFile::kCount) {
        throw std::out_of_range("register index out of range");
    }
    return kNames[index];
}

}  // namespace rv32
