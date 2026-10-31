#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace rv32 {

// Неверные аргументы командной строки.
class UsageError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

struct Options {
    std::string program_path;
    uint32_t mem_size = 1u << 20;  // 1 МБ
    uint32_t mem_base = 0;         // адрес, с которого начинается память
    uint32_t load_addr = 0;        // куда загрузить программу
    bool help = false;
};

// args не содержит имя программы (argv[0]).
Options parseOptions(const std::vector<std::string>& args);

const char* usageText();

}  // namespace rv32
