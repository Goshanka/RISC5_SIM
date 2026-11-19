#include "Memory.hpp"

namespace rv32 {

Memory::Memory(uint32_t size_bytes, uint32_t base_addr) : data_(size_bytes, 0), base_(base_addr) {}

size_t Memory::index(uint32_t addr, uint32_t width) const {
    if (addr % width != 0) {
        throw MemoryError("misaligned memory access", addr, width);
    }
    return rangeIndex(addr, width);
}

size_t Memory::rangeIndex(uint32_t addr, uint32_t count) const {
    const uint32_t offset = addr - base_;
    if (addr < base_ || count > size() || offset > size() - count) {
        throw MemoryError("memory access out of bounds", addr, count);
    }
    return offset;
}

uint8_t Memory::read8(uint32_t addr) const { return data_[index(addr, 1)]; }

std::span<const uint8_t> Memory::readBytes(uint32_t addr, uint32_t count) const {
    if (count == 0) {
        return {};
    }
    return std::span<const uint8_t>(data_).subspan(rangeIndex(addr, count), count);
}

uint16_t Memory::read16(uint32_t addr) const {
    size_t i = index(addr, 2);
    return static_cast<uint16_t>(data_[i] | (data_[i + 1] << 8));
}

uint32_t Memory::read32(uint32_t addr) const {
    size_t i = index(addr, 4);
    return static_cast<uint32_t>(data_[i]) | (static_cast<uint32_t>(data_[i + 1]) << 8) |
           (static_cast<uint32_t>(data_[i + 2]) << 16) |
           (static_cast<uint32_t>(data_[i + 3]) << 24);
}

void Memory::write8(uint32_t addr, uint8_t value) { data_[index(addr, 1)] = value; }

void Memory::write16(uint32_t addr, uint16_t value) {
    size_t i = index(addr, 2);
    data_[i] = static_cast<uint8_t>(value);
    data_[i + 1] = static_cast<uint8_t>(value >> 8);
}

void Memory::write32(uint32_t addr, uint32_t value) {
    size_t i = index(addr, 4);
    data_[i] = static_cast<uint8_t>(value);
    data_[i + 1] = static_cast<uint8_t>(value >> 8);
    data_[i + 2] = static_cast<uint8_t>(value >> 16);
    data_[i + 3] = static_cast<uint8_t>(value >> 24);
}

void Memory::load(uint32_t addr, std::span<const uint8_t> bytes) {
    if (bytes.empty()) {
        return;
    }
    if (addr < base_ || bytes.size() > size() || addr - base_ > size() - bytes.size()) {
        throw MemoryError("program does not fit in memory", addr,
                          static_cast<uint32_t>(bytes.size()));
    }
    std::copy(bytes.begin(), bytes.end(), data_.begin() + (addr - base_));
}

}  // namespace rv32
