#include <gtest/gtest.h>
#include <unistd.h>

#include <array>
#include <cstdlib>
#include <filesystem>
#include <fstream>

#include "Loader.hpp"

using rv32::LoadError;
using rv32::Memory;

namespace {

// Временный файл, удаляется в деструкторе.
class TempFile {
public:
    explicit TempFile(const std::vector<uint8_t>& bytes) {
        path_ = (std::filesystem::temp_directory_path() / "rv32_loader_test_XXXXXX").string();
        const int fd = mkstemp(path_.data());
        if (fd < 0) {
            throw std::runtime_error("could not create temporary test file");
        }
        close(fd);
        std::ofstream out(path_, std::ios::binary);
        out.write(reinterpret_cast<const char*>(bytes.data()),
                  static_cast<std::streamsize>(bytes.size()));
    }
    ~TempFile() { std::filesystem::remove(path_); }
    const std::string& path() const { return path_; }

private:
    std::string path_;
};

std::vector<uint8_t> elfImage(bool with_sections = false) {
    constexpr size_t section_table = 132;
    constexpr size_t section_size = 40;
    std::vector<uint8_t> bytes(with_sections ? section_table + 3 * section_size : section_table);
    const auto word = [&](size_t offset, uint32_t value) {
        for (unsigned i = 0; i < 4; ++i) {
            bytes[offset + i] = static_cast<uint8_t>(value >> (8 * i));
        }
    };
    word(0, 0x464C457F);   // ELF magic
    word(4, 0x00010101);   // ELF32, little-endian, version 1
    word(16, 0x00F30002);  // ET_EXEC, EM_RISCV
    word(20, 1);           // e_version
    word(24, 0x1014);      // e_entry
    word(28, 52);          // e_phoff
    word(40, 0x00200034);  // e_ehsize = 52, e_phentsize = 32
    word(44, 2);           // e_phnum

    word(52, 1);       // PT_LOAD
    word(56, 120);     // p_offset
    word(60, 0x1010);  // p_vaddr
    word(64, 0x2010);  // p_paddr отличается от виртуального адреса
    word(68, 8);       // p_filesz
    word(72, 8);       // p_memsz
    word(76, 5);       // PF_R | PF_X

    word(84, 1);  // PT_LOAD (данные)
    word(88, 128);
    word(92, 0x1020);
    word(100, 4);
    word(104, 8);
    word(108, 6);  // PF_R | PF_W

    word(120, 0x00000013);
    word(124, 0x00100073);  // ebreak
    word(128, 0x89ABCDEF);
    if (with_sections) {
        word(32, section_table);  // e_shoff
        word(44, 0x00280002);     // e_phnum = 2, e_shentsize = 40
        word(48, 3);              // e_shnum
        word(76, 7);              // PF_R | PF_W | PF_X у первого PT_LOAD
        const size_t text = section_table + section_size;
        word(text + 4, 1);        // SHT_PROGBITS
        word(text + 8, 6);        // SHF_ALLOC | SHF_EXECINSTR
        word(text + 12, 0x1014);  // адрес ebreak
        word(text + 16, 124);
        word(text + 20, 4);
        const size_t data = text + section_size;
        word(data + 4, 1);
        word(data + 8, 3);        // SHF_ALLOC | SHF_WRITE
        word(data + 12, 0x1010);  // остальные байты того же PT_LOAD
        word(data + 16, 120);
        word(data + 20, 4);
    }
    return bytes;
}

}  // namespace

TEST(Loader, LoadsFileAtAddressZero) {
    TempFile f({0x93, 0x02, 0x30, 0x00});  // addi x5, x0, 3
    Memory m(64);
    EXPECT_EQ(rv32::loadBinaryFile(m, f.path(), 0), 4u);
    EXPECT_EQ(m.read32(0), 0x00300293u);
}

TEST(Loader, LoadsAtGivenAddress) {
    TempFile f({1, 2, 3, 4});
    Memory m(64, 0x1000);
    rv32::loadBinaryFile(m, f.path(), 0x1010);
    EXPECT_EQ(m.read32(0x1010), 0x04030201u);
    EXPECT_EQ(m.read32(0x1000), 0u);
}

TEST(Loader, EmptyFileIsOk) {
    TempFile f({});
    Memory m(16);
    EXPECT_EQ(rv32::loadBinaryFile(m, f.path(), 0), 0u);
}

TEST(Loader, ExactFitIsOk) {
    TempFile f(std::vector<uint8_t>(16, 0xAA));
    Memory m(16);
    EXPECT_NO_THROW(rv32::loadBinaryFile(m, f.path(), 0));
}

TEST(Loader, MissingFileThrowsWithPathInMessage) {
    Memory m(16);
    try {
        rv32::loadBinaryFile(m, "/no/such/file.bin", 0);
        FAIL() << "expected LoadError";
    } catch (const LoadError& e) {
        EXPECT_NE(std::string(e.what()).find("/no/such/file.bin"), std::string::npos);
    }
}

TEST(Loader, DirectoryIsNotAFile) {
    Memory m(16);
    EXPECT_THROW(rv32::loadBinaryFile(m, std::filesystem::temp_directory_path().string(), 0),
                 LoadError);
}

TEST(Loader, TooLargeFileThrows) {
    TempFile f(std::vector<uint8_t>(17, 0));
    Memory m(16);
    EXPECT_THROW(rv32::loadBinaryFile(m, f.path(), 0), LoadError);
}

TEST(Loader, DoesNotFitAtAddressThrows) {
    TempFile f({1, 2, 3, 4});
    Memory m(16);
    EXPECT_THROW(rv32::loadBinaryFile(m, f.path(), 14), LoadError);
}

TEST(Loader, AddressBelowBaseThrows) {
    TempFile f({1, 2, 3, 4});
    Memory m(16, 0x1000);
    EXPECT_THROW(rv32::loadBinaryFile(m, f.path(), 0), LoadError);
}

TEST(Loader, ElfUsesVirtualAddressesAndEntryAndClearsBss) {
    TempFile f(elfImage());
    Memory m(64, 0x1000);
    m.write32(0x1024, 0xFFFFFFFF);
    const auto image = rv32::loadProgramFile(m, f.path(), 0);
    EXPECT_EQ(image.entry, 0x1014u);
    ASSERT_EQ(image.code.size(), 1u);
    EXPECT_EQ(image.code[0].address, 0x1010u);
    EXPECT_EQ(image.code[0].size, 8u);
    EXPECT_EQ(m.read32(0x1014), 0x00100073u);
    EXPECT_EQ(m.read32(0x1020), 0x89ABCDEFu);
    EXPECT_EQ(m.read32(0x1024), 0u);
}

TEST(Loader, TruncatedElfDoesNotLoadEarlierSegments) {
    auto bytes = elfImage();
    bytes.pop_back();
    TempFile f(bytes);
    Memory m(64, 0x1000);
    m.write32(0x1010, 0xFFFFFFFF);
    EXPECT_THROW(rv32::loadProgramFile(m, f.path(), 0), LoadError);
    EXPECT_EQ(m.read32(0x1010), 0xFFFFFFFFu);
}

TEST(Loader, ListingSkipsDataInAnExecutableSegment) {
    TempFile f(elfImage(true));
    Memory m(64, 0x1000);
    const auto image = rv32::loadProgramFile(m, f.path(), 0);
    ASSERT_EQ(image.code.size(), 1u);
    EXPECT_EQ(image.code[0].address, 0x1014u);
    EXPECT_EQ(image.code[0].size, 4u);
    EXPECT_EQ(m.read32(0x1010), 0x00000013u);
}
