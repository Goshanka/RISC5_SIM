#include "Options.hpp"

#include <cerrno>
#include <cstdlib>

namespace rv32 {

namespace {

uint32_t parseNumber(const std::string& option, const std::string& text) {
    if (text.empty() || text[0] == '-') {
        throw UsageError("invalid value for " + option + ": '" + text + "'");
    }
    char* end = nullptr;
    errno = 0;
    const unsigned long long v = std::strtoull(text.c_str(), &end, 0);  // 10, 0x16, 0 восьмеричное
    if (errno != 0 || *end != '\0' || v > UINT32_MAX) {
        throw UsageError("invalid value for " + option + ": '" + text + "'");
    }
    return static_cast<uint32_t>(v);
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
           "  --dump-regs          print registers when the program stops\n"
           "  --disasm             print the program listing and exit (objdump -d layout)\n"
           "  --trace              print retired instructions and register changes to stderr\n"
           "  -h, --help           show this help\n";
}

Options parseOptions(const std::vector<std::string>& args) {
    Options opt;
    bool load_addr_set = false;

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
    // Память не должна выходить за 32-битное адресное пространство.
    if (static_cast<uint64_t>(opt.mem_base) + opt.mem_size > (uint64_t{1} << 32)) {
        throw UsageError("memory range (--mem-base + --mem-size) exceeds the 32-bit address space");
    }
    return opt;
}

}  // namespace rv32
