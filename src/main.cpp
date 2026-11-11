#include <iostream>
#include <string>
#include <vector>

#include "Cpu.hpp"
#include "Disasm.hpp"
#include "Dump.hpp"
#include "Loader.hpp"
#include "Memory.hpp"
#include "Options.hpp"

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
        const size_t size = rv32::loadBinaryFile(memory, opt.program_path, opt.load_addr);
        if (opt.disasm) {
            rv32::disassembleRange(std::cout, memory, opt.load_addr, size);
            return 0;
        }

        rv32::Cpu cpu(memory, opt.load_addr);
        try {
            cpu.run(opt.max_instructions);
        } catch (const rv32::CpuError& e) {
            std::cerr << "error: " << e.what() << '\n';
            if (opt.dump_regs) {
                rv32::dumpRegisters(std::cout, cpu.regs(), cpu.pc());
            }
            return 1;
        }

        if (opt.dump_regs) {
            rv32::dumpRegisters(std::cout, cpu.regs(), cpu.pc());
        }
        if (!cpu.halted()) {
            std::cerr << "stopped: instruction limit reached (" << cpu.instructionsRetired()
                      << " instructions)\n";
            return 1;
        }
        std::cerr << "halted after " << cpu.instructionsRetired() << " instructions, exit code "
                  << cpu.exitCode() << '\n';
        return cpu.exitCode() & 0xFF;
    } catch (const rv32::UsageError& e) {
        std::cerr << "error: " << e.what() << "\n\n" << rv32::usageText();
        return 2;
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << '\n';
        return 1;
    }
}
