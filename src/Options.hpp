#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

#include "BranchPredictor.hpp"

namespace rv32 {

// Неверные аргументы командной строки.
class UsageError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// Максимальный размер памяти (--mem-size): 256 МБ. Память выделяется целиком при запуске,
// поэтому большие значения только вызвали бы std::bad_alloc или задушили систему.
constexpr uint32_t kMaxMemSize = 256u << 20;

enum class Mode { Functional, Pipeline };

struct Options {
    std::string program_path;
    uint32_t mem_size = 1u << 20;   // 1 МБ
    uint32_t mem_base = 0;          // адрес, с которого начинается память
    uint32_t load_addr = 0;         // куда загрузить программу
    uint64_t max_instructions = 0;  // 0 = без ограничения
    uint64_t max_cycles = 0;        // 0 = без ограничения
    Mode mode = Mode::Functional;
    PredictorKind predictor = PredictorKind::None;
    bool forwarding = true;
    bool step = false;
    bool stats = false;
    bool dump_regs = false;  // напечатать регистры в конце работы
    bool disasm = false;     // только напечатать листинг программы, не выполнять
    bool trace = false;      // трасса выполненных команд
    bool help = false;
};

// args не содержит имя программы (argv[0]).
Options parseOptions(const std::vector<std::string>& args);

const char* usageText();

}  // namespace rv32
