#include "Options.hpp"

#include <cerrno>
#include <cstdlib>

namespace rv32 {

namespace {

uint64_t parseNumber(const std::string& option, const std::string& text,
                     uint64_t max = UINT32_MAX) {
    const auto first = text.find_first_not_of(" \t\n\v\f\r");
    if (first == std::string::npos || text[first] == '-') {
        throw UsageError("invalid value for " + option + ": '" + text + "'");
    }
    char* end = nullptr;
    errno = 0;
    const unsigned long long v = std::strtoull(text.c_str(), &end, 0);  // 10, 0x16, 0 восьмеричное
    if (errno != 0 || end == text.c_str() || *end != '\0' || v > max) {
        throw UsageError("invalid value for " + option + ": '" + text + "'");
    }
    return v;
}

}  // namespace

const char* usageText() {
    return "Usage: rv32sim [options] <program.bin|program.elf>\n"
           "\n"
           "Options:\n"
           "  --mem-size <bytes>   memory size (default 1048576, max 268435456)\n"
           "  --mem-base <addr>    first memory address (default 0)\n"
           "  --load-addr <addr>   where to load a flat binary (default: --mem-base)\n"
           "  --max-instr <n>      stop after n instructions (default: no limit)\n"
           "  --mode=func|pipe     execution mode (default: func)\n"
           "  --no-forwarding     disable forwarding in pipeline mode\n"
           "  --predictor=none|1bit|2bit  branch predictor (default: none)\n"
           "  --max-cycles <n>     stop after n pipeline cycles (default: no limit)\n"
           "  --step              run one pipeline cycle per Enter and show the stages\n"
           "  --stats             print pipeline statistics to stderr\n"
           "  --dump-regs          print registers when the program stops\n"
           "  --disasm             print the program listing and exit (objdump -d layout)\n"
           "  --trace              print retired instructions and register changes to stderr\n"
           "  -h, --help           show this help\n";
}

Options parseOptions(const std::vector<std::string>& args) {
    Options opt;
    bool load_addr_set = false;
    bool max_cycles_set = false;
    bool predictor_set = false;

    for (size_t i = 0; i < args.size(); ++i) {
        const std::string& a = args[i];
        auto value = [&]() -> const std::string& {
            if (i + 1 >= args.size()) {
                throw UsageError("option " + a + " requires a value");
            }
            return args[++i];
        };

        if (a == "-h" || a == "--help") {
            opt.help = true;
        } else if (a == "--mem-size") {
            opt.mem_size = parseNumber(a, value());
            if (opt.mem_size == 0) {
                throw UsageError("--mem-size must be greater than 0");
            }
            if (opt.mem_size > kMaxMemSize) {
                throw UsageError("--mem-size must be at most " + std::to_string(kMaxMemSize) +
                                 " bytes (256 MiB)");
            }
        } else if (a == "--mem-base") {
            opt.mem_base = parseNumber(a, value());
        } else if (a == "--max-instr") {
            opt.max_instructions = parseNumber(a, value());
        } else if (a.starts_with("--mode=")) {
            if (a == "--mode=func") {
                opt.mode = Mode::Functional;
            } else if (a == "--mode=pipe") {
                opt.mode = Mode::Pipeline;
            } else {
                throw UsageError("invalid mode: " + a.substr(7));
            }
        } else if (a == "--no-forwarding") {
            opt.forwarding = false;
        } else if (a.starts_with("--predictor=")) {
            predictor_set = true;
            const auto name = a.substr(12);
            if (name == "none") {
                opt.predictor = PredictorKind::None;
            } else if (name == "1bit") {
                opt.predictor = PredictorKind::OneBit;
            } else if (name == "2bit") {
                opt.predictor = PredictorKind::TwoBit;
            } else {
                throw UsageError("invalid branch predictor: " + name);
            }
        } else if (a == "--max-cycles") {
            opt.max_cycles = parseNumber(a, value(), UINT64_MAX);
            max_cycles_set = true;
        } else if (a == "--step") {
            opt.step = true;
        } else if (a == "--stats") {
            opt.stats = true;
        } else if (a == "--dump-regs") {
            opt.dump_regs = true;
        } else if (a == "--disasm") {
            opt.disasm = true;
        } else if (a == "--trace") {
            opt.trace = true;
        } else if (a == "--load-addr") {
            opt.load_addr = parseNumber(a, value());
            load_addr_set = true;
        } else if (a.size() > 1 && a[0] == '-') {
            throw UsageError("unknown option: " + a);
        } else if (!opt.program_path.empty()) {
            throw UsageError("unexpected extra argument: " + a);
        } else {
            opt.program_path = a;
        }
    }

    if (!load_addr_set) {
        opt.load_addr = opt.mem_base;
    }
    if (!opt.help && opt.program_path.empty()) {
        throw UsageError("no program file given");
    }
    if (!opt.help && opt.mode == Mode::Functional &&
        (!opt.forwarding || opt.step || opt.stats || max_cycles_set || predictor_set)) {
        throw UsageError(
            "--no-forwarding, --predictor, --step, --stats and --max-cycles require --mode=pipe");
    }
    // Память не должна выходить за 32-битное адресное пространство.
    if (static_cast<uint64_t>(opt.mem_base) + opt.mem_size > (uint64_t{1} << 32)) {
        throw UsageError("memory range (--mem-base + --mem-size) exceeds the 32-bit address space");
    }
    return opt;
}

}  // namespace rv32
