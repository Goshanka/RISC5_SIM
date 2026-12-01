#include "Pipeline.hpp"

#include <iomanip>
#include <ostream>
#include <sstream>
#include <utility>

#include "Cpu.hpp"
#include "Disasm.hpp"

namespace rv32 {

Pipeline::Pipeline(Memory& memory, uint32_t entry_pc, std::ostream& out, std::ostream& err,
                   std::ostream* trace, bool forwarding, std::unique_ptr<BranchPredictor> predictor)
    : memory_(memory),
      out_(out),
      err_(err),
      trace_(trace),
      forwarding_(forwarding),
      predictor_(std::move(predictor)),
      pc_(entry_pc),
      fetch_pc_(entry_pc) {}

void Pipeline::retire(const Executed& entry) {
    if (entry.fault) {
        std::rethrow_exception(entry.fault);
    }

    std::optional<RegisterFile> before;
    if (trace_) {
        before.emplace(regs_);
    }
    const auto pc = entry.pc;
    const auto& in = entry.in;
    const auto& result = entry.result;
    if (const auto exit = commitInstruction(memory_, regs_, in, pc, result, out_, err_)) {
        halted_ = true;
        exit_code_ = *exit;
        ex_mem_.reset();
        id_ex_.reset();
        if_id_.reset();
    } else {
        pc_ = result.next_pc;
    }
    ++stats_.retired;
    if (isControlTransfer(in.op)) {
        predictor_->update(in, pc, result.taken, result.next_pc);
        ++stats_.predictions;
        if (entry.mispredicted) {
            ++stats_.mispredictions;
            ++stats_.flushes;
        }
    }
    if (trace_) {
        traceInstruction(*trace_, in, pc, *before, regs_);
    }

    // Запись становится видимой в WB. Если она меняет уже выбранную
    // команду, заново выбираем все младшие команды после записи.
    if (isStore(in.op)) {
        const uint32_t modified_word = result.address & ~3u;
        const auto modified = [modified_word](const auto& slot) {
            return slot && slot->pc == modified_word;
        };
        if (modified(ex_mem_) || modified(id_ex_) || modified(if_id_)) {
            ex_mem_.reset();
            id_ex_.reset();
            if_id_.reset();
            fetch_pc_ = pc_;
        }
    }
}

void Pipeline::fetch() {
    Fetched entry{.pc = fetch_pc_};
    try {
        entry.raw = fetchWord(memory_, fetch_pc_);
    } catch (const CpuError&) {
        entry.fault = std::current_exception();
    }
    if_id_ = entry;
    fetch_pc_ += 4;
}

void Pipeline::tick() {
    if (halted_) {
        return;
    }
    ++stats_.cycles;

    // Обновляем стадии от старших к младшим, чтобы одна команда
    // за такт прошла только одну границу и WB был виден в ID.
    if (mem_wb_) {
        retire(*mem_wb_);
        if (halted_) {
            mem_wb_.reset();
            return;
        }
    }

    const auto wb = std::exchange(mem_wb_, std::nullopt);
    mem_wb_ = std::exchange(ex_mem_, std::nullopt);
    if (mem_wb_) {
        auto& entry = *mem_wb_;
        if (!entry.fault) {
            try {
                readLoad(memory_, entry.in, entry.pc, entry.result);
            } catch (const CpuError&) {
                entry.fault = std::current_exception();
            }
        }
        if (entry.fault) {
            id_ex_.reset();
            if_id_.reset();
            return;
        }
    }

    const auto ex = std::exchange(id_ex_, std::nullopt);
    if (ex) {
        auto& entry = ex_mem_.emplace(Executed{ex->pc, ex->in, {}, ex->fault});
        if (!entry.fault) {
            const auto operand = [&](unsigned reg, uint32_t value) {
                if (forwarding_ && reg != 0) {
                    if (mem_wb_ && mem_wb_->in.rd == reg && !isLoad(mem_wb_->in.op)) {
                        return mem_wb_->result.value;  // EX → EX
                    }
                    if (wb && wb->in.rd == reg) {
                        return wb->result.value;  // MEM → EX
                    }
                }
                return value;
            };
            try {
                entry.result = evaluate(ex->in, ex->pc, operand(ex->in.rs1, ex->a),
                                        operand(ex->in.rs2, ex->b));
                entry.mispredicted = entry.result.next_pc != ex->predicted_pc;
            } catch (const CpuError&) {
                entry.fault = std::current_exception();
            }
        }
        if (entry.fault || entry.mispredicted) {
            if_id_.reset();
            if (entry.mispredicted) {
                fetch_pc_ = entry.result.next_pc;
            }
            return;
        }
    }

    if (if_id_) {
        const Instruction in = decode(if_id_->raw);
        const auto dependsOn = [&](const auto& producer) {
            if (!producer) {
                return false;
            }
            // ECALL читает аргументы и может вернуть значение в a0 на WB.
            const auto& previous = producer->in;
            if (previous.op == Op::ECALL) {
                return true;
            }
            return previous.rd != 0 && (previous.rd == in.rs1 || previous.rd == in.rs2);
        };
        const bool wait_ex = dependsOn(ex_mem_) && (!forwarding_ || isLoad(ex_mem_->in.op) ||
                                                    ex_mem_->in.op == Op::ECALL);
        const bool wait_mem = dependsOn(mem_wb_) && (!forwarding_ || mem_wb_->in.op == Op::ECALL);
        if (wait_ex || wait_mem) {
            ++stats_.stalls;
            return;
        }
        const auto pc = if_id_->pc;
        if (isControlTransfer(in.op)) {
            fetch_pc_ = predictor_->predict(in, pc);
        }
        id_ex_ = Decoded{pc, in, if_id_->fault, regs_.read(in.rs1), regs_.read(in.rs2), fetch_pc_};
    }

    fetch();
}

void Pipeline::dumpStages(std::ostream& out) const {
    // Собственный поток сохраняет формат чисел в потоке вызывающего кода.
    std::ostringstream line;
    const auto show = [&](const char* stage, uint32_t address, const Instruction* in,
                          bool fault = false) {
        line << "  " << stage << " 0x" << std::hex << std::setfill('0') << std::setw(8) << address;
        if (fault) {
            line << " <fault>";
        } else if (in) {
            line << ' ' << disassemble(*in, address);
        }
    };
    const auto showSlot = [&](const char* stage, const auto& slot) {
        if (slot) {
            show(stage, slot->pc, &slot->in, static_cast<bool>(slot->fault));
        } else {
            line << "  " << stage << " -";
        }
    };
    line << "cycle " << stats_.cycles;
    if (halted_) {
        line << "  IF -";
    } else {
        show("IF", fetch_pc_, nullptr);
    }
    if (if_id_) {
        const auto in = decode(if_id_->raw);
        show("ID", if_id_->pc, &in, static_cast<bool>(if_id_->fault));
    } else {
        line << "  ID -";
    }
    showSlot("EX", id_ex_);
    showSlot("MEM", ex_mem_);
    showSlot("WB", mem_wb_);
    out << line.str() << '\n';
}

void dumpPipelineStats(std::ostream& out, const PipelineStats& stats) {
    const double cpi = stats.retired ? static_cast<double>(stats.cycles) / stats.retired : 0.0;
    std::ostringstream line;
    line << "stats: instructions=" << stats.retired << " cycles=" << stats.cycles
         << " cpi=" << std::fixed << std::setprecision(2) << cpi << " stalls=" << stats.stalls
         << " flushes=" << stats.flushes << " predictions=" << stats.predictions
         << " mispredictions=" << stats.mispredictions << '\n';
    out << line.str();
}

}  // namespace rv32
