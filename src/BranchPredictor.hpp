#pragma once

#include <memory>

#include "Decoder.hpp"

namespace rv32 {

enum class PredictorKind { None, OneBit, TwoBit };

class BranchPredictor {
public:
    virtual ~BranchPredictor() = default;

    virtual uint32_t predict(const Instruction& in, uint32_t pc) const = 0;
    virtual void update(const Instruction& in, uint32_t pc, bool taken, uint32_t next_pc) = 0;
};

std::unique_ptr<BranchPredictor> makeBranchPredictor(PredictorKind kind);

}  // namespace rv32
