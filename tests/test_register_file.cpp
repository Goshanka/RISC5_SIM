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

TEST(RegisterFile, AbiNames) {
    EXPECT_STREQ(rv32::abiName(0), "zero");
    EXPECT_STREQ(rv32::abiName(1), "ra");
    EXPECT_STREQ(rv32::abiName(2), "sp");
    EXPECT_STREQ(rv32::abiName(5), "t0");
    EXPECT_STREQ(rv32::abiName(8), "s0");
    EXPECT_STREQ(rv32::abiName(10), "a0");
    EXPECT_STREQ(rv32::abiName(17), "a7");
    EXPECT_STREQ(rv32::abiName(18), "s2");
    EXPECT_STREQ(rv32::abiName(27), "s11");
    EXPECT_STREQ(rv32::abiName(28), "t3");
    EXPECT_STREQ(rv32::abiName(31), "t6");
    EXPECT_THROW(rv32::abiName(32), std::out_of_range);
}
