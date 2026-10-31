#pragma once

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>

#include "Memory.hpp"

namespace rv32 {

// Ошибка загрузки программы: нет файла, не удалось прочитать, не помещается в память.
class LoadError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// Читает плоский бинарный файл и кладёт его в память по адресу addr.
// Возвращает число загруженных байт.
size_t loadBinaryFile(Memory& memory, const std::string& path, uint32_t addr);

}  // namespace rv32
