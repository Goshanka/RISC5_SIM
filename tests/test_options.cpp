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

TEST(Options, DumpRegsAndMaxInstr) {
    auto o = parseOptions({"--dump-regs", "--max-instr", "1000", "p.bin"});
    EXPECT_TRUE(o.dump_regs);
    EXPECT_EQ(o.max_instructions, 1000u);
    auto d = parseOptions({"p.bin"});
    EXPECT_FALSE(d.dump_regs);
    EXPECT_EQ(d.max_instructions, 0u);
}

TEST(Options, Disasm) {
    EXPECT_TRUE(parseOptions({"--disasm", "p.bin"}).disasm);
    EXPECT_FALSE(parseOptions({"p.bin"}).disasm);
}

TEST(Options, Trace) {
    EXPECT_TRUE(parseOptions({"--trace", "p.elf"}).trace);
    EXPECT_FALSE(parseOptions({"p.elf"}).trace);
}

TEST(Options, MemSizeLimit) {
    EXPECT_NO_THROW(parseOptions({"--mem-size", "268435456", "a.bin"}));
    EXPECT_THROW(parseOptions({"--mem-size", "268435457", "a.bin"}), UsageError);
    EXPECT_THROW(parseOptions({"--mem-size", "0xFFFFFFFF", "a.bin"}), UsageError);
    EXPECT_EQ(rv32::kMaxMemSize, 268435456u);
}

TEST(Options, MemoryMustFitIn32BitAddressSpace) {
    EXPECT_NO_THROW(parseOptions({"--mem-base", "0xFFF00000", "--mem-size", "1048576", "a.bin"}));
    EXPECT_THROW(parseOptions({"--mem-base", "0xFFF00001", "--mem-size", "1048576", "a.bin"}),
                 UsageError);
}
