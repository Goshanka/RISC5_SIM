#include "Loader.hpp"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <system_error>
#include <vector>

namespace rv32 {

namespace {

std::string hex(uint32_t v) {
    std::ostringstream os;
    os << "0x" << std::hex << v;
    return os.str();
}

}  // namespace

size_t loadBinaryFile(Memory& memory, const std::string& path, uint32_t addr) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec)) {
        throw LoadError("cannot open '" + path + "': file not found");
    }
    const uintmax_t file_size = std::filesystem::file_size(path, ec);
    if (ec) {
        throw LoadError("cannot read '" + path + "': " + ec.message());
    }

    // Проверяем размер до чтения, чтобы не выделять память под огромный файл.
    const uintmax_t base = memory.base();
    const uintmax_t end = base + memory.size();
    if (addr < base || addr + file_size > end) {
        throw LoadError("program '" + path + "' (" + std::to_string(file_size) +
                        " bytes) does not fit in memory at " + hex(addr) + " (memory: " +
                        hex(memory.base()) + ".." + hex(static_cast<uint32_t>(end - 1)) + ")");
    }

    std::ifstream in(path, std::ios::binary);
    if (!in) {
        throw LoadError("cannot open '" + path + "'");
    }
    std::vector<uint8_t> bytes(static_cast<size_t>(file_size));
    in.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (static_cast<uintmax_t>(in.gcount()) != file_size) {
        throw LoadError("error while reading '" + path + "'");
    }

    memory.load(addr, bytes);
    return bytes.size();
}

}  // namespace rv32
