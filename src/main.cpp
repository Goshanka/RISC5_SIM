#include <iostream>
#include <string>
#include <vector>

#include "Cpu.hpp"
#include "Disasm.hpp"
#include "Dump.hpp"
#include "Loader.hpp"
#include "Memory.hpp"
#include "Options.hpp"
#include "Pipeline.hpp"

namespace {

std::string run(rv32::Cpu& cpu, const rv32::Options& opt) {
    cpu.run(opt.max_instructions);
    return "instruction limit reached (" + std::to_string(cpu.instructionsRetired()) +
           " instructions)";
}

std::string run(rv32::Pipeline& cpu, const rv32::Options& opt) {
    if (opt.step) {
        cpu.dumpStages(std::cerr);
    }
    while (!cpu.halted()) {
        if (opt.max_instructions && cpu.instructionsRetired() >= opt.max_instructions) {
            return "instruction limit reached (" + std::to_string(cpu.instructionsRetired()) +
                   " instructions)";
        }
        if (opt.max_cycles && cpu.stats().cycles >= opt.max_cycles) {
            return "cycle limit reached (" + std::to_string(cpu.stats().cycles) + " cycles)";
        }
        if (opt.step) {
            std::string input;
            if (!std::getline(std::cin, input)) {
                return "end of input during step mode";
            }
        }
        cpu.tick();
        if (opt.step) {
            cpu.dumpStages(std::cerr);
        }
    }
    return {};
}

void reportStats(const rv32::Cpu&, const rv32::Options&) {}

void reportStats(const rv32::Pipeline& cpu, const rv32::Options& opt) {
    if (opt.stats) {
        rv32::dumpPipelineStats(std::cerr, cpu.stats());
    }
}

template <typename Core>
int execute(Core& cpu, const rv32::Options& opt) {
    std::string reason;
    try {
        reason = run(cpu, opt);
    } catch (const rv32::CpuError& e) {
        std::cerr << "error: " << e.what() << '\n';
        reportStats(cpu, opt);
        if (opt.dump_regs) {
            rv32::dumpRegisters(std::cout, cpu.regs(), cpu.pc());
        }
        return 1;
    }

    reportStats(cpu, opt);
    if (opt.dump_regs) {
        rv32::dumpRegisters(std::cout, cpu.regs(), cpu.pc());
    }
    if (!cpu.halted()) {
        std::cerr << "stopped: " << reason << '\n';
        return 1;
    }
    std::cerr << "halted after " << cpu.instructionsRetired() << " instructions, exit code "
              << cpu.exitCode() << '\n';
    return cpu.exitCode() & 0xFF;
}

}  // namespace

// Коды возврата симулятора: 0..255 — код завершения самой программы (ecall exit),
// 1 — ошибка загрузки или выполнения, 2 — неверные аргументы.
int main(int argc, char** argv) {
    try {
        const rv32::Options opt =
            rv32::parseOptions(std::vector<std::string>(argv + 1, argv + argc));
        if (opt.help) {
            std::cout << rv32::usageText();
            return 0;
        }

        rv32::Memory memory(opt.mem_size, opt.mem_base);
        const auto program = rv32::loadProgramFile(memory, opt.program_path, opt.load_addr);
        if (opt.disasm) {
            for (const auto& range : program.code) {
                rv32::disassembleRange(std::cout, memory, range.address, range.size);
            }
            return 0;
        }

        auto* trace = opt.trace ? &std::cerr : nullptr;
        if (opt.mode == rv32::Mode::Pipeline) {
            rv32::Pipeline cpu(memory, program.entry, std::cout, std::cerr, trace, opt.forwarding,
                               rv32::makeBranchPredictor(opt.predictor));
            return execute(cpu, opt);
        }
        rv32::Cpu cpu(memory, program.entry, std::cout, std::cerr, trace);
        return execute(cpu, opt);
    } catch (const rv32::UsageError& e) {
        std::cerr << "error: " << e.what() << "\n\n" << rv32::usageText();
        return 2;
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << '\n';
        return 1;
    }
}
