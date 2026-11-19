#include <gtest/gtest.h>

#include <array>
#include <initializer_list>
#include <sstream>
#include <string>
#include <vector>

#include "Cpu.hpp"
#include "Encode.hpp"

using namespace enc;
using rv32::Cpu;
using rv32::CpuError;
using rv32::Memory;

namespace {

constexpr unsigned a0 = 10;
constexpr unsigned a7 = 17;

// Память с программой по адресу 0 и процессор, готовый её выполнять.
struct Machine {
    Memory mem;
    Cpu cpu;

    Machine(std::initializer_list<uint32_t> program, uint32_t mem_size = 4096)
        : mem(mem_size), cpu(mem, 0) {
        uint32_t addr = 0;
        for (uint32_t word : program) {
            mem.write32(addr, word);
            addr += 4;
        }
    }

    uint32_t x(unsigned i) const { return cpu.regs().read(i); }
};

}  // namespace

TEST(Cpu, FirstProgramFromStage03) {
    Machine m{addi(5, 0, 3), addi(6, 0, 4), add(7, 5, 6), ebreak()};
    m.cpu.run();
    EXPECT_TRUE(m.cpu.halted());
    EXPECT_EQ(m.x(5), 3u);
    EXPECT_EQ(m.x(6), 4u);
    EXPECT_EQ(m.x(7), 7u);
    EXPECT_EQ(m.cpu.instructionsRetired(), 4u);
}

TEST(Cpu, StepExecutesExactlyOneInstruction) {
    Machine m{addi(1, 0, 1), addi(2, 0, 2), ebreak()};
    EXPECT_EQ(m.cpu.step(), Cpu::Status::Running);
    EXPECT_EQ(m.cpu.pc(), 4u);
    EXPECT_EQ(m.x(1), 1u);
    EXPECT_EQ(m.x(2), 0u);
}

TEST(Cpu, X0StaysZero) {
    Machine m{addi(0, 0, 5), add(1, 0, 0), addi(2, 0, 7), add(0, 2, 2), ebreak()};
    m.cpu.run();
    EXPECT_EQ(m.x(0), 0u);
    EXPECT_EQ(m.x(1), 0u);
}

TEST(Cpu, AluInstructions) {
    Machine m{addi(1, 0, -1),  // x1 = 0xFFFFFFFF
              addi(2, 0, 1),
              add(3, 1, 2),    // 0
              sub(4, 2, 1),    // 1 - (-1) = 2
              slt(5, 1, 2),    // -1 < 1 -> 1
              sltu(6, 1, 2),   // 0xFFFFFFFF < 1 -> 0
              srai(7, 1, 4),   // -1 >> 4 = -1
              srli(8, 1, 28),  // 0xF
              slli(9, 2, 31),  // 0x80000000
              xor_(10, 1, 2),  // 0xFFFFFFFE
              andi(11, 1, 0x7F0),
              ori(12, 0, 0x555),
              sltiu(13, 0, -1),  // 0 < 0xFFFFFFFF -> 1
              ebreak()};
    m.cpu.run();
    EXPECT_EQ(m.x(3), 0u);
    EXPECT_EQ(m.x(4), 2u);
    EXPECT_EQ(m.x(5), 1u);
    EXPECT_EQ(m.x(6), 0u);
    EXPECT_EQ(m.x(7), 0xFFFFFFFFu);
    EXPECT_EQ(m.x(8), 0xFu);
    EXPECT_EQ(m.x(9), 0x80000000u);
    EXPECT_EQ(m.x(10), 0xFFFFFFFEu);
    EXPECT_EQ(m.x(11), 0x7F0u);
    EXPECT_EQ(m.x(12), 0x555u);
    EXPECT_EQ(m.x(13), 1u);
}

TEST(Cpu, LuiAndAuipc) {
    Machine m{lui(1, 0x12345),    // 0x12345000
              addi(1, 1, 0x678),  // 0x12345678
              auipc(2, 1),        // pc = 8 -> 8 + 0x1000
              lui(3, 0xFFFFF),    // 0xFFFFF000
              ebreak()};
    m.cpu.run();
    EXPECT_EQ(m.x(1), 0x12345678u);
    EXPECT_EQ(m.x(2), 0x1008u);
    EXPECT_EQ(m.x(3), 0xFFFFF000u);
}

TEST(Cpu, LoadsAndStores) {
    Machine m{addi(1, 0, 0x100),               // база
              addi(2, 0, -2),                  // 0xFFFFFFFE
              sw(2, 0, 1),       lw(3, 0, 1),  // 0xFFFFFFFE
              lb(4, 0, 1),                     // байт 0xFE -> знаковое расширение
              lbu(5, 0, 1),                    // 0xFE
              lh(6, 0, 1),                     // 0xFFFE -> знаковое расширение
              lhu(7, 0, 1),                    // 0xFFFE
              sb(0, 1, 1),                     // обнуляем байт 1: слово 0xFFFF00FE
              lw(8, 0, 1),       sh(0, 2, 1),  // обнуляем полуслово 2: слово 0x000000FE
              lw(9, 0, 1),       addi(10, 1, 8),
              sw(2, -4, 10),  // отрицательное смещение: пишем по 0x104
              lw(11, 4, 1),      ebreak()};
    m.cpu.run();
    EXPECT_EQ(m.x(3), 0xFFFFFFFEu);
    EXPECT_EQ(m.x(4), 0xFFFFFFFEu);
    EXPECT_EQ(m.x(5), 0xFEu);
    EXPECT_EQ(m.x(6), 0xFFFFFFFEu);
    EXPECT_EQ(m.x(7), 0xFFFEu);
    EXPECT_EQ(m.x(8), 0xFFFF00FEu);
    EXPECT_EQ(m.x(9), 0xFEu);
    EXPECT_EQ(m.x(11), 0xFFFFFFFEu);
    EXPECT_EQ(m.mem.read32(0x104), 0xFFFFFFFEu);
}

TEST(Cpu, LoopSumsOneToTen) {
    Machine m{addi(1, 0, 0),                  // sum
              addi(2, 0, 1),                  // i
              addi(3, 0, 11),                 // предел
              add(1, 1, 2),                   // 12: loop:
              addi(2, 2, 1),  bne(2, 3, -8),  // назад к loop
              ebreak()};
    m.cpu.run();
    EXPECT_EQ(m.x(1), 55u);
    EXPECT_EQ(m.cpu.instructionsRetired(), 3u + 10u * 3u + 1u);
}

TEST(Cpu, CallAndReturn) {
    Machine m{jal(1, 8),        // 0: вызов, ra = 4
              ebreak(),         // 4: сюда возвращаемся
              addi(a0, 0, 42),  // 8: функция
              jalr(0, 0, 1)};   // 12: ret
    m.cpu.run();
    EXPECT_EQ(m.x(a0), 42u);
    EXPECT_EQ(m.x(1), 4u);
    EXPECT_EQ(m.cpu.pc(), 4u);  // pc остаётся на ebreak
    EXPECT_EQ(m.cpu.instructionsRetired(), 4u);
}

TEST(Cpu, JalrWithRdEqualRs1UsesOldValue) {
    Machine m{addi(1, 0, 12),  // 0
              jalr(1, 0, 1),   // 4: переход на 12, x1 = 8
              ebreak(),        // 8: пропускается
              addi(2, 0, 7),   // 12
              ebreak()};       // 16
    m.cpu.run();
    EXPECT_EQ(m.x(1), 8u);
    EXPECT_EQ(m.x(2), 7u);
    EXPECT_EQ(m.cpu.pc(), 16u);
}

TEST(Cpu, JalrClearsLowestBitOfTarget) {
    Machine m{addi(1, 0, 13),  // 0
              jalr(2, 0, 1),   // 4: цель 13 -> 12
              ebreak(),        // 8
              ebreak()};       // 12
    m.cpu.run();
    EXPECT_EQ(m.cpu.pc(), 12u);
    EXPECT_EQ(m.x(2), 8u);
}

TEST(Cpu, BranchesDistinguishSignedAndUnsigned) {
    Machine m{addi(1, 0, -1),  // 0
              addi(2, 0, 1),   // 4
              blt(1, 2, 8),    // 8: -1 < 1, переход на 16
              addi(3, 0, 99),  // 12: пропускается
              bltu(1, 2, 8),   // 16: 0xFFFFFFFF < 1 неверно, идём дальше
              addi(4, 0, 5),   // 20
              ebreak()};       // 24
    m.cpu.run();
    EXPECT_EQ(m.x(3), 0u);
    EXPECT_EQ(m.x(4), 5u);
}

TEST(Cpu, FenceIsNop) {
    Machine m{0x0FF0000Fu, addi(1, 0, 1), ebreak()};
    m.cpu.run();
    EXPECT_EQ(m.x(1), 1u);
}

TEST(Cpu, EcallExitSetsExitCode) {
    Machine m{addi(a7, 0, 93), addi(a0, 0, 5), ecall()};
    EXPECT_EQ(m.cpu.run(), Cpu::Status::Halted);
    EXPECT_EQ(m.cpu.exitCode(), 5);
    EXPECT_EQ(m.cpu.pc(), 8u);
}

TEST(Cpu, EcallExitNegativeCode) {
    Machine m{addi(a7, 0, 93), addi(a0, 0, -1), ecall()};
    m.cpu.run();
    EXPECT_EQ(m.cpu.exitCode(), -1);
}

TEST(Cpu, EcallPrintsAndWritesToGuestStreams) {
    Memory memory(128);
    memory.write32(0, ecall());
    memory.write32(4, ecall());
    memory.write32(8, ecall());
    memory.write32(12, ecall());
    const std::array<uint8_t, 4> message{'H', 'i', 0, '!'};
    memory.load(64, message);
    std::ostringstream out, err;
    Cpu cpu(memory, 0, out, err);

    cpu.regs().write(a7, 4);
    cpu.regs().write(a0, 64);
    cpu.step();
    cpu.regs().write(a7, 11);
    cpu.regs().write(a0, ' ');
    cpu.step();
    cpu.regs().write(a7, 1);
    cpu.regs().write(a0, static_cast<uint32_t>(-42));
    cpu.step();
    cpu.regs().write(a7, 64);
    cpu.regs().write(a0, 2);
    cpu.regs().write(11, 64);
    cpu.regs().write(12, message.size());
    cpu.step();

    EXPECT_EQ(out.str(), "Hi -42");
    EXPECT_EQ(err.str(), std::string("Hi\0!", 4));
    EXPECT_EQ(cpu.regs().read(a0), 4u);
}

TEST(CpuErrors, EcallInvalidOutputRangeHasNoSideEffects) {
    Memory memory(16, 0xFFFFFFF0);
    memory.write32(0xFFFFFFF0, ecall());
    memory.write8(0xFFFFFFFF, 'Z');
    std::ostringstream out, err;
    Cpu cpu(memory, 0xFFFFFFF0, out, err);
    cpu.regs().write(a7, 4);
    cpu.regs().write(a0, 0xFFFFFFFF);
    EXPECT_THROW(cpu.step(), CpuError);

    cpu.regs().write(a7, 64);
    cpu.regs().write(a0, 1);
    cpu.regs().write(11, 0xFFFFFFFF);
    cpu.regs().write(12, 2);
    EXPECT_THROW(cpu.step(), CpuError);
    EXPECT_TRUE(out.str().empty());
    EXPECT_EQ(cpu.regs().read(a0), 1u);
    EXPECT_EQ(cpu.pc(), 0xFFFFFFF0u);
    EXPECT_EQ(cpu.instructionsRetired(), 0u);
}

TEST(Cpu, TraceUsesInstructionPcAndOnlyChangedRegisters) {
    Memory memory(32);
    memory.write32(0, addi(5, 0, 3));
    memory.write32(4, addi(5, 5, 0));
    memory.write32(8, jal(1, 8));
    memory.write32(16, ebreak());
    std::ostringstream out, err, trace;
    Cpu cpu(memory, 0, out, err, &trace);
    EXPECT_EQ(cpu.run(), Cpu::Status::Halted);
    EXPECT_EQ(trace.str(),
              "pc=0x00000000 instr=0x00300293 li\tt0,3 x5=0x00000003\n"
              "pc=0x00000004 instr=0x00028293 mv\tt0,t0\n"
              "pc=0x00000008 instr=0x008000ef jal\t10 x1=0x0000000c\n"
              "pc=0x00000010 instr=0x00100073 ebreak\n");
}

TEST(Cpu, StepAfterHaltDoesNothing) {
    Machine m{ebreak(), addi(1, 0, 1)};
    m.cpu.run();
    EXPECT_EQ(m.cpu.step(), Cpu::Status::Halted);
    EXPECT_EQ(m.cpu.instructionsRetired(), 1u);
    EXPECT_EQ(m.x(1), 0u);
}

TEST(Cpu, RunStopsAtInstructionLimit) {
    Machine m{jal(0, 0)};  // бесконечный цикл
    EXPECT_EQ(m.cpu.run(100), Cpu::Status::Running);
    EXPECT_EQ(m.cpu.instructionsRetired(), 100u);
    EXPECT_FALSE(m.cpu.halted());
}

// ---- ошибки: диагностика с адресом и значением команды, состояние не портится ----

TEST(CpuErrors, IllegalInstruction) {
    Machine m{addi(1, 0, 1), 0x00000000u};
    try {
        m.cpu.run();
        FAIL() << "expected CpuError";
    } catch (const CpuError& e) {
        EXPECT_EQ(e.pc(), 4u);
        EXPECT_EQ(e.raw(), 0u);
        const std::string msg = e.what();
        EXPECT_NE(msg.find("illegal instruction"), std::string::npos);
        EXPECT_NE(msg.find("pc=0x00000004"), std::string::npos);
        EXPECT_NE(msg.find("instr=0x00000000"), std::string::npos);
    }
    EXPECT_EQ(m.cpu.pc(), 4u);  // pc указывает на упавшую команду
    EXPECT_EQ(m.x(1), 1u);
}

TEST(CpuErrors, MisalignedLoad) {
    Machine m{addi(1, 0, 1), lw(2, 0, 1)};
    EXPECT_THROW(m.cpu.run(), CpuError);
    EXPECT_EQ(m.cpu.pc(), 4u);
    EXPECT_EQ(m.x(2), 0u);
}

TEST(CpuErrors, StoreOutOfBounds) {
    Machine m{lui(1, 0x10), sw(0, 0, 1)};  // адрес 0x10000, память 4 КБ
    EXPECT_THROW(m.cpu.run(), CpuError);
    EXPECT_EQ(m.cpu.pc(), 4u);
}

TEST(CpuErrors, InstructionFetchOutOfBounds) {
    // Память 16 байт: после четырёх команд pc = 16 выходит за границу.
    Machine tiny({addi(0, 0, 0), addi(0, 0, 0), addi(0, 0, 0), addi(0, 0, 0)}, 16);
    try {
        tiny.cpu.run();
        FAIL() << "expected CpuError";
    } catch (const CpuError& e) {
        EXPECT_EQ(e.pc(), 16u);
        EXPECT_NE(std::string(e.what()).find("instruction fetch failed"), std::string::npos);
    }
}

TEST(CpuErrors, MisalignedJumpTargetDoesNotWriteRd) {
    Machine m{jal(1, 2)};
    EXPECT_THROW(m.cpu.run(), CpuError);
    EXPECT_EQ(m.cpu.pc(), 0u);
    EXPECT_EQ(m.x(1), 0u);
}

TEST(CpuErrors, MisalignedBranchOnlyFailsWhenTaken) {
    Machine not_taken{bne(0, 0, 2), ebreak()};
    EXPECT_NO_THROW(not_taken.cpu.run());
    EXPECT_EQ(not_taken.cpu.pc(), 4u);

    Machine taken{beq(0, 0, 2)};
    EXPECT_THROW(taken.cpu.run(), CpuError);
}

TEST(CpuErrors, UnsupportedEcall) {
    Machine m{addi(a7, 0, 2), ecall()};
    try {
        m.cpu.run();
        FAIL() << "expected CpuError";
    } catch (const CpuError& e) {
        EXPECT_EQ(e.pc(), 4u);
        EXPECT_EQ(e.raw(), 0x73u);
    }
}
