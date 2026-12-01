#include <gtest/gtest.h>

#include <algorithm>
#include <initializer_list>
#include <sstream>

#include "Cpu.hpp"
#include "Encode.hpp"
#include "Pipeline.hpp"

namespace {

void writeProgram(rv32::Memory& memory, std::initializer_list<uint32_t> words) {
    uint32_t pc = memory.base();
    for (const auto word : words) {
        memory.write32(pc, word);
        pc += 4;
    }
}

void runToHalt(rv32::Pipeline& pipeline) {
    while (!pipeline.halted() && pipeline.stats().cycles < 256) {
        pipeline.tick();
    }
    ASSERT_TRUE(pipeline.halted());
}

TEST(Pipeline, IndependentInstructionsRetireInOrder) {
    rv32::Memory memory(16, 0x80000000);
    writeProgram(memory,
                 {enc::addi(1, 0, 5), enc::addi(2, 0, 7), enc::addi(3, 0, 9), enc::ebreak()});
    std::ostringstream io;
    rv32::Pipeline pipeline(memory, memory.base(), io, io);
    for (int i = 0; i < 4; ++i) {
        pipeline.tick();
    }
    EXPECT_EQ(pipeline.instructionsRetired(), 0u);
    EXPECT_EQ(pipeline.regs().read(1), 0u);

    runToHalt(pipeline);
    EXPECT_EQ(pipeline.stats().cycles, 8u);
    EXPECT_EQ(pipeline.instructionsRetired(), 4u);
    EXPECT_EQ(pipeline.stats().stalls, 0u);
    EXPECT_EQ(pipeline.regs().read(1), 5u);
    EXPECT_EQ(pipeline.regs().read(2), 7u);
    EXPECT_EQ(pipeline.regs().read(3), 9u);
    EXPECT_EQ(pipeline.pc(), 0x8000000cu);
}

TEST(Pipeline, ForwardingAndInterlocksProduceTheSameState) {
    rv32::Memory initial(128);
    writeProgram(initial,
                 {enc::addi(1, 0, 64), enc::addi(2, 0, 7), enc::sw(2, 0, 1), enc::lw(3, 0, 1),
                  enc::add(4, 3, 2), enc::addi(4, 4, 1), enc::add(5, 4, 3), enc::ebreak()});
    std::ostringstream out;
    std::ostringstream reference_trace;
    auto reference_memory = initial;
    rv32::Cpu reference(reference_memory, 0, out, out, &reference_trace);
    ASSERT_EQ(reference.run(32), rv32::Cpu::Status::Halted);

    for (bool forwarding : {true, false}) {
        auto memory = initial;
        std::ostringstream trace;
        rv32::Pipeline pipeline(memory, 0, out, out, &trace, forwarding);
        runToHalt(pipeline);

        EXPECT_EQ(pipeline.stats().stalls, forwarding ? 1u : 8u);
        EXPECT_EQ(pipeline.stats().cycles, forwarding ? 13u : 20u);
        EXPECT_EQ(trace.str(), reference_trace.str());
        EXPECT_EQ(pipeline.regs().read(5), 22u);
        EXPECT_EQ(memory.read32(64), 7u);
        const auto bytes = memory.readBytes(0, memory.size());
        const auto reference_bytes = reference_memory.readBytes(0, reference_memory.size());
        EXPECT_TRUE(std::equal(bytes.begin(), bytes.end(), reference_bytes.begin()));
    }
}

TEST(Pipeline, TakenBranchDiscardsWrongPathAndCostsTwoCycles) {
    rv32::Memory memory(16);
    writeProgram(memory, {enc::beq(0, 0, 12), enc::sw(0, 0, 0), 0xffffffffu, enc::ebreak()});
    std::ostringstream io;
    rv32::Pipeline pipeline(memory, 0, io, io);

    runToHalt(pipeline);
    EXPECT_EQ(pipeline.stats().cycles, 8u);
    EXPECT_EQ(pipeline.instructionsRetired(), 2u);
    EXPECT_EQ(pipeline.stats().predictions, 1u);
    EXPECT_EQ(pipeline.stats().mispredictions, 1u);
    EXPECT_EQ(pipeline.stats().flushes, 1u);
    EXPECT_EQ(memory.read32(0), enc::beq(0, 0, 12));
}

TEST(Pipeline, PredictedLoopTargetsSaveTwoCyclesPerCorrectPrediction) {
    rv32::Memory memory(32);
    writeProgram(memory,
                 {enc::addi(1, 0, 10), enc::addi(1, 1, -1), enc::bne(1, 0, -4), enc::ebreak()});
    std::ostringstream io;
    for (const auto kind :
         {rv32::PredictorKind::None, rv32::PredictorKind::OneBit, rv32::PredictorKind::TwoBit}) {
        rv32::Pipeline pipeline(memory, 0, io, io, nullptr, true, rv32::makeBranchPredictor(kind));
        runToHalt(pipeline);
        const unsigned misses = kind == rv32::PredictorKind::None ? 9 : 2;
        EXPECT_EQ(pipeline.regs().read(1), 0u);
        EXPECT_EQ(pipeline.instructionsRetired(), 22u);
        EXPECT_EQ(pipeline.stats().predictions, 10u);
        EXPECT_EQ(pipeline.stats().mispredictions, misses);
        EXPECT_EQ(pipeline.stats().flushes, misses);
        EXPECT_EQ(pipeline.stats().cycles, 26u + 2 * misses);
    }
}

TEST(Pipeline, TwoBitPredictionRemembersTakenInnerLoopAcrossExits) {
    rv32::Memory memory(32);
    writeProgram(memory,
                 {enc::addi(1, 0, 3), enc::addi(2, 0, 10), enc::addi(2, 2, -1), enc::bne(2, 0, -4),
                  enc::addi(1, 1, -1), enc::bne(1, 0, -16), enc::ebreak()});
    std::ostringstream io;
    for (const auto kind : {rv32::PredictorKind::OneBit, rv32::PredictorKind::TwoBit}) {
        rv32::Pipeline pipeline(memory, 0, io, io, nullptr, true, rv32::makeBranchPredictor(kind));
        runToHalt(pipeline);
        EXPECT_EQ(pipeline.instructionsRetired(), 71u);
        EXPECT_EQ(pipeline.stats().predictions, 33u);
        EXPECT_EQ(pipeline.stats().mispredictions, kind == rv32::PredictorKind::OneBit ? 8u : 6u);
    }
}

TEST(Pipeline, IndirectTargetChangeDiscardsSpeculativeFault) {
    rv32::Memory memory(44);
    writeProgram(memory, {enc::addi(1, 0, 16), enc::jal(0, 36), 0xffffffffu, 0xffffffffu,
                          enc::addi(1, 0, 24), enc::jal(0, 20), enc::ebreak(), 0xffffffffu,
                          0xffffffffu, 0xffffffffu, enc::jalr(0, 0, 1)});
    std::ostringstream io;
    rv32::Pipeline pipeline(memory, 0, io, io, nullptr, true,
                            rv32::makeBranchPredictor(rv32::PredictorKind::TwoBit));
    runToHalt(pipeline);
    EXPECT_EQ(pipeline.instructionsRetired(), 7u);
    EXPECT_EQ(pipeline.stats().predictions, 4u);
    EXPECT_EQ(pipeline.stats().mispredictions, 2u);
    EXPECT_EQ(pipeline.pc(), 24u);
}

TEST(Pipeline, FaultLeavesYoungerStoreUncommitted) {
    rv32::Memory memory(64);
    writeProgram(memory, {enc::addi(1, 0, 55), enc::lw(2, 3, 0), enc::sw(1, 32, 0), enc::ebreak()});
    std::ostringstream io;
    rv32::Pipeline pipeline(memory, 0, io, io);

    while (pipeline.stats().cycles < 8 && pipeline.instructionsRetired() == 0) {
        pipeline.tick();
    }
    EXPECT_EQ(pipeline.stats().cycles, 5u);
    EXPECT_EQ(pipeline.pc(), 4u);
    EXPECT_EQ(pipeline.regs().read(1), 55u);
    EXPECT_EQ(memory.read32(32), 0u);

    try {
        pipeline.tick();
        FAIL() << "expected an exception for the misaligned load";
    } catch (const rv32::CpuError& error) {
        EXPECT_EQ(error.pc(), 4u);
        EXPECT_EQ(error.raw(), enc::lw(2, 3, 0));
    }
    EXPECT_EQ(pipeline.instructionsRetired(), 1u);
    EXPECT_EQ(pipeline.pc(), 4u);
    EXPECT_EQ(memory.read32(32), 0u);
    EXPECT_THROW(pipeline.tick(), rv32::CpuError);
}

TEST(Pipeline, StoreToPrefetchedInstructionRefetchesIt) {
    rv32::Memory memory(64);
    writeProgram(memory, {enc::lw(1, 32, 0), enc::sw(1, 8, 0), 0xffffffffu, enc::addi(2, 0, 7)});
    memory.write32(32, enc::ebreak());
    std::ostringstream io;
    rv32::Pipeline pipeline(memory, 0, io, io);

    runToHalt(pipeline);
    EXPECT_EQ(pipeline.instructionsRetired(), 3u);
    EXPECT_EQ(pipeline.pc(), 8u);
    EXPECT_EQ(pipeline.regs().read(2), 0u);
    EXPECT_EQ(memory.read32(8), enc::ebreak());
}

TEST(Pipeline, EcallOutputAndReturnValueAreVisibleInProgramOrder) {
    rv32::Memory memory(64);
    writeProgram(memory, {enc::addi(10, 0, 1), enc::addi(11, 0, 48), enc::addi(12, 0, 2),
                          enc::addi(17, 0, 64), enc::ecall(), enc::addi(5, 10, 1), enc::ebreak()});
    memory.write8(48, 'o');
    memory.write8(49, 'k');
    std::ostringstream out, err;
    rv32::Pipeline pipeline(memory, 0, out, err);

    runToHalt(pipeline);
    EXPECT_EQ(out.str(), "ok");
    EXPECT_TRUE(err.str().empty());
    EXPECT_EQ(pipeline.regs().read(5), 3u);
}

}  // namespace
