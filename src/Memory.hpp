#pragma once

#include <cstdint>
#include <span>
#include <stdexcept>
#include <vector>

namespace rv32 {

// Ошибка обращения к памяти: выход за границы или нарушение выравнивания.
class MemoryError : public std::runtime_error {
public:
    MemoryError(const char* what, uint32_t addr, uint32_t size)
        : std::runtime_error(what), addr_(addr), size_(size) {}

    uint32_t addr() const { return addr_; }
    uint32_t size() const { return size_; }

private:
    uint32_t addr_;
    uint32_t size_;
};

// Плоская память Адреса: [base, base + size).
class Memory {
public:
    explicit Memory(uint32_t size_bytes = 1u << 20, uint32_t base_addr = 0);

    uint8_t read8(uint32_t addr) const;
    uint16_t read16(uint32_t addr) const;
    uint32_t read32(uint32_t addr) const;
    // Читает диапазон байтов без требований к выравниванию.
    std::span<const uint8_t> readBytes(uint32_t addr, uint32_t count) const;

    void write8(uint32_t addr, uint8_t value);
    void write16(uint32_t addr, uint16_t value);
    void write32(uint32_t addr, uint32_t value);

    // Копирует байты в память (для загрузчика программ). Выравнивание не требуется.
    void load(uint32_t addr, std::span<const uint8_t> bytes);

    uint32_t size() const { return static_cast<uint32_t>(data_.size()); }
    uint32_t base() const { return base_; }

private:
    // Проверяет диапазон и выравнивание, возвращает индекс в data_.
    size_t index(uint32_t addr, uint32_t width) const;
    size_t rangeIndex(uint32_t addr, uint32_t count) const;

    std::vector<uint8_t> data_;
    uint32_t base_;
};

}  // namespace rv32
