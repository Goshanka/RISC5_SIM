#pragma once

#include <array>
#include <cstdint>

namespace rv32 {

// 32 регистра общего назначения x0..x31. x0 всегда равен нулю.
// pc хранится отдельно, в Cpu.
class RegisterFile {
public:
    static constexpr unsigned kCount = 32;

    // Номер регистра >= 32 приводит к std::out_of_range.
    uint32_t read(unsigned index) const;

    // Запись в x0 игнорируется.
    void write(unsigned index, uint32_t value);

    const std::array<uint32_t, kCount>& all() const { return regs_; }

private:
    std::array<uint32_t, kCount> regs_{};
};

// ABI-имя регистра: 0 -> "zero", 1 -> "ra", 10 -> "a0" и т. д. Для index >= 32 бросает
// std::out_of_range.
const char* abiName(unsigned index);

}  // namespace rv32
