#include <gtest/gtest.h>

#include "Options.hpp"

using rv32::parseOptions;
using rv32::UsageError;

TEST(Options, Defaults) {
    auto o = parseOptions({"prog.bin"});
    EXPECT_EQ(o.program_path, "prog.bin");
    EXPECT_EQ(o.mem_size, 1u << 20);
    EXPECT_EQ(o.mem_base, 0u);
    EXPECT_EQ(o.load_addr, 0u);
    EXPECT_FALSE(o.help);
}

TEST(Options, ParsesDecimalAndHex) {
    auto o = parseOptions({"--mem-size", "4096", "--mem-base", "0x80000000", "p.bin"});
    EXPECT_EQ(o.mem_size, 4096u);
    EXPECT_EQ(o.mem_base, 0x80000000u);
}

TEST(Options, LoadAddrDefaultsToMemBase) {
    auto o = parseOptions({"--mem-base", "0x1000", "p.bin"});
    EXPECT_EQ(o.load_addr, 0x1000u);
}

TEST(Options, ExplicitLoadAddr) {
    auto o = parseOptions({"--mem-base", "0x1000", "--load-addr", "0x1100", "p.bin"});
    EXPECT_EQ(o.load_addr, 0x1100u);
}

TEST(Options, HelpDoesNotRequireProgram) {
    EXPECT_TRUE(parseOptions({"--help"}).help);
    EXPECT_TRUE(parseOptions({"-h"}).help);
}

TEST(Options, Errors) {
    EXPECT_THROW(parseOptions({}), UsageError);
    EXPECT_THROW(parseOptions({"a.bin", "b.bin"}), UsageError);
    EXPECT_THROW(parseOptions({"--bogus", "a.bin"}), UsageError);
    EXPECT_THROW(parseOptions({"a.bin", "--mem-size"}), UsageError);
    EXPECT_THROW(parseOptions({"--mem-size", "abc", "a.bin"}), UsageError);
    EXPECT_THROW(parseOptions({"--mem-size", "12x", "a.bin"}), UsageError);
    EXPECT_THROW(parseOptions({"--mem-size", "-5", "a.bin"}), UsageError);
    EXPECT_THROW(parseOptions({"--mem-size", "0", "a.bin"}), UsageError);
    EXPECT_THROW(parseOptions({"--mem-base", "0x100000000", "a.bin"}), UsageError);
}
