#include "Loader.hpp"

#include <elf.h>

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <system_error>
#include <utility>

namespace rv32 {

namespace {

class ProgramFile {
public:
    explicit ProgramFile(const std::string& path) : path_(path) {
        std::error_code ec;
        if (!std::filesystem::is_regular_file(path, ec)) {
            throw LoadError("cannot open '" + path + "': not a regular file");
        }
        input_.open(path, std::ios::binary | std::ios::ate);
        const auto end = input_.tellg();
        if (end < 0) {
            throw LoadError("cannot open '" + path + "' for reading");
        }
        size_ = static_cast<uint64_t>(end);
    }

    uint64_t size() const { return size_; }
    const std::string& path() const { return path_; }

    bool contains(uint64_t offset, uint64_t count) const {
        return offset <= size_ && count <= size_ - offset;
    }

    void read(uint64_t offset, std::span<uint8_t> bytes) {
        if (bytes.empty()) {
            return;
        }
        input_.seekg(static_cast<std::streamoff>(offset));
        if (!input_.read(reinterpret_cast<char*>(bytes.data()), bytes.size())) {
            throw LoadError("error while reading '" + path_ + "'");
        }
    }

private:
    std::string path_;
    std::ifstream input_;
    uint64_t size_;
};

std::string hex(uint32_t v) {
    std::ostringstream os;
    os << "0x" << std::hex << v;
    return os.str();
}

bool fitsMemory(const Memory& memory, uint32_t addr, uint64_t size) {
    const uint64_t end = uint64_t{memory.base()} + memory.size();
    return addr >= memory.base() && addr <= end && size <= end - addr;
}

size_t loadRaw(Memory& memory, ProgramFile& file, uint32_t addr) {
    if (!fitsMemory(memory, addr, file.size())) {
        const uint64_t end = uint64_t{memory.base()} + memory.size();
        throw LoadError("program '" + file.path() + "' (" + std::to_string(file.size()) +
                        " bytes) does not fit in memory at " + hex(addr) + " (memory: " +
                        hex(memory.base()) + ".." + hex(static_cast<uint32_t>(end - 1)) + ")");
    }
    std::vector<uint8_t> bytes(static_cast<size_t>(file.size()));
    file.read(0, bytes);
    memory.load(addr, bytes);
    return bytes.size();
}

uint32_t littleEndian(std::span<const uint8_t> bytes, size_t offset, size_t width = 4) {
    uint32_t value = 0;
    for (size_t i = 0; i < width; ++i) {
        value |= uint32_t{bytes[offset + i]} << (8 * i);
    }
    return value;
}

struct Segment {
    uint32_t offset;
    uint32_t address;
    uint32_t file_size;
    uint32_t mem_size;
};

void useExecutableSections(ProgramFile& file, std::span<const uint8_t> header,
                           ProgramImage& image) {
    const uint64_t table = littleEndian(header, offsetof(Elf32_Ehdr, e_shoff));
    const uint32_t count = littleEndian(header, offsetof(Elf32_Ehdr, e_shnum), 2);
    std::array<uint8_t, sizeof(Elf32_Shdr)> shdr;
    if (table < header.size() || count == 0 ||
        littleEndian(header, offsetof(Elf32_Ehdr, e_shentsize), 2) != shdr.size() ||
        !file.contains(table, count * shdr.size())) {
        return;
    }

    std::vector<ProgramImage::CodeRange> sections;
    for (uint32_t i = 1; i < count; ++i) {
        file.read(table + i * shdr.size(), shdr);
        const uint32_t flags = littleEndian(shdr, offsetof(Elf32_Shdr, sh_flags));
        if ((flags & (SHF_ALLOC | SHF_EXECINSTR)) != (SHF_ALLOC | SHF_EXECINSTR) ||
            littleEndian(shdr, offsetof(Elf32_Shdr, sh_type)) == SHT_NOBITS) {
            continue;
        }
        const uint32_t addr = littleEndian(shdr, offsetof(Elf32_Shdr, sh_addr));
        const uint32_t size = littleEndian(shdr, offsetof(Elf32_Shdr, sh_size));
        const uint32_t offset = littleEndian(shdr, offsetof(Elf32_Shdr, sh_offset));
        const uint64_t end = uint64_t{addr} + size;
        if ((addr & 3u) || size < 4 || !file.contains(offset, size)) {
            continue;
        }
        const auto contains = [addr, end](const ProgramImage::CodeRange& range) {
            return addr >= range.address && end <= uint64_t{range.address} + range.size;
        };
        if (std::any_of(image.code.begin(), image.code.end(), contains)) {
            sections.push_back({addr, size});
        }
    }
    if (!sections.empty()) {
        image.code = std::move(sections);
    }
}

ProgramImage loadElf(Memory& memory, ProgramFile& file) {
    const auto invalid = [&](const std::string& detail) {
        return LoadError("invalid ELF '" + file.path() + "': " + detail);
    };

    std::array<uint8_t, sizeof(Elf32_Ehdr)> header;
    if (!file.contains(0, header.size())) {
        throw invalid("truncated header");
    }
    file.read(0, header);
    if (header[EI_CLASS] != ELFCLASS32 || header[EI_DATA] != ELFDATA2LSB ||
        littleEndian(header, offsetof(Elf32_Ehdr, e_machine), 2) != EM_RISCV) {
        throw invalid("expected little-endian ELF32 for RISC-V");
    }
    if (header[EI_VERSION] != EV_CURRENT ||
        littleEndian(header, offsetof(Elf32_Ehdr, e_version)) != EV_CURRENT ||
        littleEndian(header, offsetof(Elf32_Ehdr, e_ehsize), 2) != header.size()) {
        throw invalid("unsupported ELF header");
    }
    if (littleEndian(header, offsetof(Elf32_Ehdr, e_type), 2) != ET_EXEC) {
        throw invalid("expected an executable (ET_EXEC)");
    }

    ProgramImage image{littleEndian(header, offsetof(Elf32_Ehdr, e_entry)), {}};
    const uint64_t table = littleEndian(header, offsetof(Elf32_Ehdr, e_phoff));
    const uint32_t stride = littleEndian(header, offsetof(Elf32_Ehdr, e_phentsize), 2);
    const uint32_t count = littleEndian(header, offsetof(Elf32_Ehdr, e_phnum), 2);
    std::array<uint8_t, sizeof(Elf32_Phdr)> phdr;
    if (table < header.size() || stride != phdr.size() || count == 0 || count == PN_XNUM ||
        !file.contains(table, uint64_t{stride} * count)) {
        throw invalid("invalid or unsupported program header table");
    }

    std::vector<Segment> segments;
    bool entry_in_code = false;
    for (uint32_t i = 0; i < count; ++i) {
        file.read(table + uint64_t{stride} * i, phdr);
        const uint32_t type = littleEndian(phdr, offsetof(Elf32_Phdr, p_type));
        if (type == PT_INTERP) {
            throw invalid("dynamic interpreter is unsupported");
        }
        if (type != PT_LOAD) {
            continue;
        }
        const Segment segment{
            littleEndian(phdr, offsetof(Elf32_Phdr, p_offset)),
            littleEndian(phdr, offsetof(Elf32_Phdr, p_vaddr)),
            littleEndian(phdr, offsetof(Elf32_Phdr, p_filesz)),
            littleEndian(phdr, offsetof(Elf32_Phdr, p_memsz)),
        };
        if (segment.file_size > segment.mem_size ||
            (segment.file_size != 0 && !file.contains(segment.offset, segment.file_size))) {
            throw invalid("invalid PT_LOAD file range");
        }
        if (segment.mem_size == 0) {
            continue;
        }
        if (!fitsMemory(memory, segment.address, segment.mem_size)) {
            throw invalid("PT_LOAD segment at " + hex(segment.address) + " does not fit in memory");
        }
        segments.push_back(segment);
        if (littleEndian(phdr, offsetof(Elf32_Phdr, p_flags)) & PF_X) {
            const uint64_t file_end = uint64_t{segment.address} + segment.file_size;
            entry_in_code |=
                image.entry >= segment.address && uint64_t{image.entry} + 4 <= file_end;
            const uint64_t first_word = (uint64_t{segment.address} + 3) & ~uint64_t{3};
            if (first_word + 4 <= file_end) {
                image.code.push_back({static_cast<uint32_t>(first_word),
                                      static_cast<size_t>(file_end - first_word)});
            }
        }
    }
    if ((image.entry & 3u) || !entry_in_code) {
        throw invalid("entry point " + hex(image.entry) +
                      " is not an aligned instruction in an executable segment");
    }
    useExecutableSections(file, header, image);

    // При ошибке чтения память вызывающего кода остаётся целой.
    Memory loaded = memory;
    std::array<uint8_t, 16 * 1024> buffer;
    for (const Segment& segment : segments) {
        uint32_t offset = 0;
        while (offset < segment.file_size) {
            const auto chunk = std::span(buffer).first(
                std::min<size_t>(buffer.size(), segment.file_size - offset));
            file.read(uint64_t{segment.offset} + offset, chunk);
            loaded.load(segment.address + offset, chunk);
            offset += chunk.size();
        }
        if (offset < segment.mem_size) {
            buffer.fill(0);
            while (offset < segment.mem_size) {
                const auto chunk = std::span(buffer).first(
                    std::min<size_t>(buffer.size(), segment.mem_size - offset));
                loaded.load(segment.address + offset, chunk);
                offset += chunk.size();
            }
        }
    }
    memory = std::move(loaded);
    return image;
}

}  // namespace

size_t loadBinaryFile(Memory& memory, const std::string& path, uint32_t addr) {
    ProgramFile file(path);
    return loadRaw(memory, file, addr);
}

ProgramImage loadProgramFile(Memory& memory, const std::string& path, uint32_t raw_addr) {
    ProgramFile file(path);
    std::array<uint8_t, SELFMAG> magic;
    if (file.contains(0, magic.size())) {
        file.read(0, magic);
        if (magic == std::array<uint8_t, SELFMAG>{ELFMAG0, ELFMAG1, ELFMAG2, ELFMAG3}) {
            return loadElf(memory, file);
        }
    }
    return {raw_addr, {{raw_addr, loadRaw(memory, file, raw_addr)}}};
}

}  // namespace rv32
