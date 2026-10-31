#include <gtest/gtest.h>

#include <array>

#include "Memory.hpp"

using rv32::Memory;
using rv32::MemoryError;

TEST(Memory, StartsZeroed) {
    Memory m(16);
    EXPECT_EQ(m.read32(0), 0u);
    EXPECT_EQ(m.read32(12), 0u);
}

TEST(Memory, Write32IsLittleEndian) {
    Memory m(16);
    m.write32(0, 0x11223344);
    EXPECT_EQ(m.read8(0), 0x44);
    EXPECT_EQ(m.read8(1), 0x33);
    EXPECT_EQ(m.read8(2), 0x22);
    EXPECT_EQ(m.read8(3), 0x11);
}

TEST(Memory, Read32FromBytes) {
    Memory m(16);
    m.write8(4, 0x78);
    m.write8(5, 0x56);
    m.write8(6, 0x34);
    m.write8(7, 0x12);
    EXPECT_EQ(m.read32(4), 0x12345678u);
}

TEST(Memory, Halfword) {
    Memory m(16);
    m.write16(2, 0xABCD);
    EXPECT_EQ(m.read16(2), 0xABCDu);
    EXPECT_EQ(m.read8(2), 0xCD);
    EXPECT_EQ(m.read8(3), 0xAB);
}

TEST(Memory, OutOfBoundsThrows) {
    Memory m(16);
    EXPECT_THROW(m.read32(16), MemoryError);
    EXPECT_THROW(m.read32(0x100), MemoryError);
    EXPECT_THROW(m.read8(16), MemoryError);
    EXPECT_THROW(m.write16(16, 1), MemoryError);
    EXPECT_NO_THROW(m.read32(12));
    EXPECT_NO_THROW(m.read8(15));
}

TEST(Memory, AddressNearUint32MaxDoesNotWrap) {
    Memory m(16);
    EXPECT_THROW(m.read32(0xFFFFFFFC), MemoryError);
    EXPECT_THROW(m.read8(0xFFFFFFFF), MemoryError);
}

TEST(Memory, MisalignedThrows) {
    Memory m(16);
    EXPECT_THROW(m.read32(1), MemoryError);
    EXPECT_THROW(m.read32(2), MemoryError);
    EXPECT_THROW(m.read16(1), MemoryError);
    EXPECT_THROW(m.write32(3, 0), MemoryError);
    EXPECT_NO_THROW(m.read16(2));
}

TEST(Memory, BaseAddress) {
    Memory m(16, 0x80000000);
    m.write32(0x80000000, 0xDEADBEEF);
    EXPECT_EQ(m.read32(0x80000000), 0xDEADBEEFu);
    EXPECT_THROW(m.read32(0), MemoryError);
    EXPECT_THROW(m.read32(0x7FFFFFFC), MemoryError);
    EXPECT_THROW(m.read32(0x80000010), MemoryError);
}

TEST(Memory, ErrorCarriesAddressAndSize) {
    Memory m(16);
    try {
        m.read32(100);
        FAIL() << "expected MemoryError";
    } catch (const MemoryError& e) {
        EXPECT_EQ(e.addr(), 100u);
        EXPECT_EQ(e.size(), 4u);
    }
}

TEST(Memory, LoadCopiesBytes) {
    Memory m(16);
    const std::array<uint8_t, 4> prog{0x93, 0x02, 0x30, 0x00};
    m.load(4, prog);
    EXPECT_EQ(m.read32(4), 0x00300293u);
}

TEST(Memory, LoadTooLargeThrows) {
    Memory m(8);
    const std::array<uint8_t, 9> big{};
    EXPECT_THROW(m.load(0, big), MemoryError);
    const std::array<uint8_t, 4> small{};
    EXPECT_THROW(m.load(6, small), MemoryError);
    EXPECT_NO_THROW(m.load(4, small));
}
