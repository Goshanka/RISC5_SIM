#include <gtest/gtest.h>

#include <stdexcept>

#include "RegisterFile.hpp"

using rv32::RegisterFile;

TEST(RegisterFile, StartsZeroed) {
    RegisterFile rf;
    for (unsigned i = 0; i < RegisterFile::kCount; ++i) {
        EXPECT_EQ(rf.read(i), 0u);
    }
}

TEST(RegisterFile, WriteThenRead) {
    RegisterFile rf;
    rf.write(5, 0xDEADBEEF);
    EXPECT_EQ(rf.read(5), 0xDEADBEEFu);
}

TEST(RegisterFile, RegistersAreIndependent) {
    RegisterFile rf;
    rf.write(1, 1);
    rf.write(31, 31);
    EXPECT_EQ(rf.read(1), 1u);
    EXPECT_EQ(rf.read(31), 31u);
    EXPECT_EQ(rf.read(2), 0u);
}

TEST(RegisterFile, X0IgnoresWrites) {
    RegisterFile rf;
    rf.write(0, 123);
    EXPECT_EQ(rf.read(0), 0u);
}

TEST(RegisterFile, InvalidIndexThrows) {
    RegisterFile rf;
    EXPECT_THROW(rf.read(32), std::out_of_range);
    EXPECT_THROW(rf.write(32, 1), std::out_of_range);
}
