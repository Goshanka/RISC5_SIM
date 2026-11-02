#pragma once

#include <cstdint>

#include "Decoder.hpp"

namespace rv32 {

// Операции АЛУ. Одна и та же операция обслуживает команду с регистром и с константой:
// add и addi выполняют ADD, slt и slti выполняют SLT и т. д.
enum class AluOp : uint8_t { ADD, SUB, SLL, SLT, SLTU, XOR, SRL, SRA, OR, AND };

// Результат операции над двумя 32-битными операндами. Все операции определены для любых
// входов: переполнение сложения и вычитания «заворачивается» по модулю 2^32, число сдвига
// берётся из 5 младших бит b.
uint32_t alu(AluOp op, uint32_t a, uint32_t b);

// Какая операция АЛУ нужна команде. Для арифметики и логики (add, addi, sub, slt, ...) это
// одноимённая операция. Для всех остальных команд (загрузки, сохранения, jalr, auipc, jal)
// АЛУ только складывает: считает адрес или цель перехода.
AluOp aluOpFor(Op op);

// Условие ветвления beq, bne, blt, bge, bltu, bgeu. Для остальных команд возвращает false.
bool branchTaken(Op op, uint32_t a, uint32_t b);

}  // namespace rv32
