#include <gtest/gtest.h>

#include <array>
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
        static int counter = 0;
        path_ = (std::filesystem::temp_directory_path() /
                 ("rv32_loader_test_" + std::to_string(counter++) + ".bin"))
                    .string();
        std::ofstream out(path_, std::ios::binary);
        out.write(reinterpret_cast<const char*>(bytes.data()),
                  static_cast<std::streamsize>(bytes.size()));
    }
    ~TempFile() { std::filesystem::remove(path_); }
    const std::string& path() const { return path_; }

private:
    std::string path_;
};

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
