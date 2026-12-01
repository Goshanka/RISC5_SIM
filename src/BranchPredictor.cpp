#include "BranchPredictor.hpp"

#include <stdexcept>
#include <unordered_map>

namespace rv32 {
namespace {

class AlwaysNotTaken final : public BranchPredictor {
public:
    uint32_t predict(const Instruction&, uint32_t pc) const override { return pc + 4; }

    void update(const Instruction&, uint32_t, bool, uint32_t) override {}
};

// Для Max = 1 счётчик хранит исход последней ветки, для Max = 3 — четыре состояния.
template <unsigned Max>
class SaturatingPredictor final : public BranchPredictor {
public:
    uint32_t predict(const Instruction& in, uint32_t pc) const override {
        if (in.op == Op::JAL) {
            return pc + static_cast<uint32_t>(in.imm);
        }
        if (in.op == Op::JALR) {
            const auto target = indirect_targets_.find(pc);
            return target == indirect_targets_.end() ? pc + 4 : target->second;
        }
        const auto counter = counters_.find(pc);
        if (counter != counters_.end() && counter->second > Max / 2) {
            return pc + static_cast<uint32_t>(in.imm);
        }
        return pc + 4;
    }

    void update(const Instruction& in, uint32_t pc, bool taken, uint32_t next_pc) override {
        if (in.op == Op::JAL) {
            return;
        }
        if (in.op == Op::JALR) {
            indirect_targets_[pc] = next_pc;
            return;
        }
        // Слабое «не переходим» для двух бит, «не переходим» для одного.
        auto& counter = counters_.try_emplace(pc, Max / 2).first->second;
        if (taken && counter < Max) {
            ++counter;
        } else if (!taken && counter > 0) {
            --counter;
        }
    }

private:
    std::unordered_map<uint32_t, unsigned> counters_;
    std::unordered_map<uint32_t, uint32_t> indirect_targets_;
};

}  // namespace

std::unique_ptr<BranchPredictor> makeBranchPredictor(PredictorKind kind) {
    switch (kind) {
        case PredictorKind::None:
            return std::make_unique<AlwaysNotTaken>();
        case PredictorKind::OneBit:
            return std::make_unique<SaturatingPredictor<1>>();
        case PredictorKind::TwoBit:
            return std::make_unique<SaturatingPredictor<3>>();
    }
    throw std::invalid_argument("invalid branch predictor kind");
}

}  // namespace rv32
