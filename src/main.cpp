#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

#include "Loader.hpp"
#include "Memory.hpp"
#include "Options.hpp"

int main(int argc, char** argv) {
    try {
        const rv32::Options opt = rv32::parseOptions(std::vector<std::string>(argv + 1, argv + argc));
        if (opt.help) {
            std::cout << rv32::usageText();
            return 0;
        }

        rv32::Memory memory(opt.mem_size, opt.mem_base);
        const size_t n = rv32::loadBinaryFile(memory, opt.program_path, opt.load_addr);
        std::cout << "Loaded " << n << " bytes at 0x" << std::hex << opt.load_addr << std::dec
                  << '\n';
        return 0;
    } catch (const rv32::UsageError& e) {
        std::cerr << "error: " << e.what() << "\n\n" << rv32::usageText();
        return 2;
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << '\n';
        return 1;
    }
}
