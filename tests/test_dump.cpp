#include <gtest/gtest.h>

#include <sstream>

#include "Dump.hpp"

TEST(Dump, ContainsPcNamesAndValues) {
    rv32::RegisterFile regs;
    regs.write(7, 7);
    regs.write(10, 0xDEADBEEF);
    std::ostringstream os;
    rv32::dumpRegisters(os, regs, 0x1c);
    const std::string s = os.str();
    EXPECT_NE(s.find("pc = 0x0000001c"), std::string::npos);
    EXPECT_NE(s.find("x7  t2   0x00000007"), std::string::npos);
    EXPECT_NE(s.find("x10 a0   0xdeadbeef"), std::string::npos);
    EXPECT_NE(s.find("x0  zero 0x00000000"), std::string::npos);
}

TEST(Dump, PrintsAll32Registers) {
    rv32::RegisterFile regs;
    std::ostringstream os;
    rv32::dumpRegisters(os, regs, 0);
    int count = 0;
    for (size_t p = 0; (p = os.str().find("0x", p)) != std::string::npos; ++p) ++count;
    EXPECT_EQ(count, 33);  // pc + 32 регистра
}
