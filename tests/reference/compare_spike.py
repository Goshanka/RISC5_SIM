#!/usr/bin/env python3
"""Compare rv32sim and Spike on the three C examples."""

import argparse
from dataclasses import dataclass
from itertools import zip_longest
from pathlib import Path
import re
import subprocess
import sys

REFERENCE = Path(__file__).resolve().parent
PROJECT = REFERENCE.parents[1]
EXAMPLES = PROJECT / "examples/c"
MEM_BASE = "0x80000000"
PROGRAMS = {"factorial": 120, "fibonacci": 144, "sort": 19}

SIM_LINE = re.compile(r"^pc=(0x[0-9a-f]+) instr=(0x[0-9a-f]+)\s+(.+)$")
SIM_WRITE = re.compile(r"\s+x(\d+)=(0x[0-9a-f]+)(?=\s|$)")
SPIKE_LINE = re.compile(r"^core\s+0:\s+\d+\s+(0x[0-9a-f]+)\s+\((0x[0-9a-f]+)\)(.*)$")
SPIKE_WRITE = re.compile(r"\s+x\s*(\d+)\s+(0x[0-9a-f]+)(?=\s|$)")


@dataclass(frozen=True)
class Commit:
    pc: int
    instruction: int
    changes: tuple[tuple[int, int], ...]

    def __str__(self):
        registers = "".join(f" x{rd}=0x{value:08x}" for rd, value in self.changes)
        return f"pc=0x{self.pc:08x} instr=0x{self.instruction:08x}{registers}"


def parse_trace(lines, line_pattern, write_pattern, start, end):
    # rv32sim reports changes. Spike also reports writes that preserve the previous value.
    registers = [0] * 32
    started = False
    for line in lines:
        match = line_pattern.match(line)
        if not match:
            continue
        pc = int(match[1], 16) & 0xFFFFFFFF
        if not started and pc != start:
            continue
        started = True
        changes = []
        for register, word in write_pattern.findall(match[3]):
            rd = int(register)
            value = int(word, 16) & 0xFFFFFFFF
            if rd and registers[rd] != value:
                changes.append((rd, value))
                registers[rd] = value
        yield Commit(pc, int(match[2], 16), tuple(sorted(changes)))
        if pc == end:
            return
    raise ValueError(f"trace does not cover 0x{start:08x} through 0x{end:08x}")


def compare_program(args, name, expected_exit):
    elf = args.out / f"{name}.elf"
    subprocess.run(
        [args.cc, "-march=rv32i", "-mabi=ilp32", "-mno-relax", "-O1",
         "-ffreestanding", "-nostdlib", "-static", f"-Wl,--defsym=ram_base={MEM_BASE}",
         "-Wl,--no-warn-rwx-segments",
         "-T", EXAMPLES / "link.ld", "-o", elf, REFERENCE / "spike_crt0.S",
         EXAMPLES / f"{name}.c"],
        check=True,
    )
    symbols = subprocess.check_output([args.nm, "--defined-only", elf], text=True)
    addresses = {}
    for line in symbols.splitlines():
        fields = line.split()
        if len(fields) == 3 and fields[2] in {"_start", "trace_end"}:
            addresses[fields[2]] = int(fields[0], 16)
    start, end = addresses["_start"], addresses["trace_end"]

    mode = [f"--mode={args.mode}"]
    if args.predictor:
        mode.append(f"--predictor={args.predictor}")
    if args.no_forwarding:
        mode.append("--no-forwarding")
    sim_log = elf.with_suffix(".rv32sim.log")
    with sim_log.open("w") as log:
        sim = subprocess.run(
            [args.sim.resolve(), *mode, "--mem-base", MEM_BASE, "--max-instr", "5000000",
             "--trace", elf],
            stdout=subprocess.DEVNULL, stderr=log, timeout=60,
        )
    if sim.returncode != expected_exit:
        raise ValueError(f"rv32sim exit {sim.returncode}, expected {expected_exit}; see {sim_log}")

    spike_log = elf.with_suffix(".spike.log")
    with spike_log.open("w") as log:
        spike = subprocess.run(
            [args.spike, "--isa=RV32I", "-m1", "--log-commits", elf],
            stdout=subprocess.DEVNULL, stderr=log, timeout=60,
        )
    if spike.returncode:
        raise ValueError(f"Spike exit {spike.returncode}; see {spike_log}")

    with sim_log.open() as sim_lines, spike_log.open() as spike_lines:
        actual = parse_trace(sim_lines, SIM_LINE, SIM_WRITE, start, end)
        reference = parse_trace(spike_lines, SPIKE_LINE, SPIKE_WRITE, start, end)
        for i, (ours, theirs) in enumerate(zip_longest(actual, reference), 1):
            if ours != theirs:
                raise ValueError(
                    f"commit {i} differs\n  rv32sim: {ours}\n  Spike:   {theirs}"
                    f"\n  logs: {sim_log}, {spike_log}"
                )
    print(f"{name}: PASS ({i} commits)")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sim", type=Path, default=PROJECT / "build/rv32sim")
    parser.add_argument("--spike", default="spike")
    parser.add_argument("--cc", default="riscv64-unknown-elf-gcc")
    parser.add_argument("--nm", default="riscv64-unknown-elf-nm")
    parser.add_argument("--out", type=Path, default=PROJECT / "build/reference/spike-traces")
    parser.add_argument("--mode", choices=("func", "pipe"), default="func")
    parser.add_argument("--no-forwarding", action="store_true")
    parser.add_argument("--predictor", choices=("none", "1bit", "2bit"))
    args = parser.parse_args()
    if (args.no_forwarding or args.predictor) and args.mode != "pipe":
        parser.error("--no-forwarding and --predictor require --mode=pipe")
    args.out.mkdir(parents=True, exist_ok=True)
    failed = False
    for name, expected in PROGRAMS.items():
        try:
            compare_program(args, name, expected)
        except (OSError, ValueError, KeyError, subprocess.SubprocessError) as error:
            print(f"{name}: FAIL ({error})", file=sys.stderr)
            failed = True
    return int(failed)


if __name__ == "__main__":
    sys.exit(main())
