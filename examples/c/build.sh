#!/bin/sh
# Использование: ./build.sh factorial   ->   out/factorial.elf, .bin, .lst
set -e
cd "$(dirname "$0")"
name="${1:?usage: build.sh <program-name-without-.c>}"
CROSS="${CROSS:-riscv64-unknown-elf}"
mkdir -p out

# -march=rv32i -mabi=ilp32 : только базовый набор, 32-битные int/указатели
# -mno-relax               : не использовать регистр gp (мы его не настраиваем)
# -ffreestanding -nostdlib : без стандартной библиотеки, только наш crt0.S
"$CROSS-gcc" -march=rv32i -mabi=ilp32 -mno-relax -O1 -Wall -Wextra \
    -ffreestanding -nostdlib -static -Wl,-T,link.ld -Wl,--no-warn-rwx-segments \
    -o "out/$name.elf" crt0.S "$name.c"

"$CROSS-objcopy" -O binary "out/$name.elf" "out/$name.bin"   # плоский образ для симулятора
"$CROSS-objdump" -d "out/$name.elf" > "out/$name.lst"        # листинг для сверки
echo "built out/$name.bin ($(wc -c < "out/$name.bin") bytes)"
