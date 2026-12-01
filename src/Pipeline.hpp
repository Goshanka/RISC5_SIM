#pragma once

#include <exception>
#include <optional>

#include "BranchPredictor.hpp"
#include "Execution.hpp"

namespace rv32 {

struct PipelineStats {
    uint64_t cycles = 0;
    uint64_t retired = 0;
    uint64_t stalls = 0;
    uint64_t flushes = 0;
    uint64_t predictions = 0;
    uint64_t mispredictions = 0;
};

class Pipeline {
public:
    Pipeline(Memory& memory, uint32_t entry_pc, std::ostream& out, std::ostream& err,
             std::ostream* trace = nullptr, bool forwarding = true,
             std::unique_ptr<BranchPredictor> predictor = makeBranchPredictor(PredictorKind::None));

    // Один такт.
    void tick();
    void dumpStages(std::ostream& out) const;

    bool halted() const { return halted_; }
    int exitCode() const { return exit_code_; }
    uint32_t pc() const { return pc_; }
    uint64_t instructionsRetired() const { return stats_.retired; }
    const RegisterFile& regs() const { return regs_; }
    const PipelineStats& stats() const { return stats_; }

private:
    struct Fetched {
        uint32_t pc;
        uint32_t raw = 0;
        std::exception_ptr fault{};
    };

    struct Decoded {
        uint32_t pc;
        Instruction in;
        std::exception_ptr fault;
        uint32_t a;
        uint32_t b;
        uint32_t predicted_pc;
    };

    struct Executed {
        uint32_t pc;
        Instruction in;
        ExecutionResult result{};
        std::exception_ptr fault;
        bool mispredicted = false;
    };

    void retire(const Executed& entry);
    void fetch();

    Memory& memory_;
    std::ostream& out_;
    std::ostream& err_;
    std::ostream* trace_;
    bool forwarding_;
    std::unique_ptr<BranchPredictor> predictor_;
    RegisterFile regs_;
    PipelineStats stats_;
    uint32_t pc_;
    uint32_t fetch_pc_;
    bool halted_ = false;
    int exit_code_ = 0;
    std::optional<Fetched> if_id_;
    std::optional<Decoded> id_ex_;
    std::optional<Executed> ex_mem_;
    std::optional<Executed> mem_wb_;
};

void dumpPipelineStats(std::ostream& out, const PipelineStats& stats);

}  // namespace rv32
