#!/usr/bin/env python3
"""Build and run the upstream rv32ui physical-address tests."""

import argparse
from itertools import product
from pathlib import Path
import re
import subprocess
import sys

REFERENCE = Path(__file__).resolve().parent
PROJECT = REFERENCE.parents[1]
SKIPPED = {
    "fence_i": "requires the Zifencei extension",
    "ma_data": "requires successful misaligned loads and stores",
}
HALTED = re.compile(r"^halted after \d+ instructions, exit code (-?\d+)$", re.MULTILINE)


def run_test(args, elf):
    command = [args.sim.resolve(), "--max-instr", "1000000"]
    if args.compare_pipeline:
        command.extend(["--trace", "--dump-regs"])
    result = subprocess.run([*command, elf], capture_output=True, text=True, timeout=10)
    halt = HALTED.search(result.stderr)
    if not halt:
        return "FAIL", result.stderr.strip() or f"simulator exit {result.returncode}"
    if halt[1] != "0":
        return "FAIL", f"subtest {halt[1]}"
    if result.returncode:
        return "FAIL", f"simulator exit {result.returncode}"
    if args.compare_pipeline:
        for predictor, forwarding in product(("none", "1bit", "2bit"), (True, False)):
            mode = ["--mode=pipe", f"--predictor={predictor}"]
            if not forwarding:
                mode.append("--no-forwarding")
            replay = subprocess.run(
                [*command, *mode, elf], capture_output=True, text=True, timeout=10,
            )
            for field in ("returncode", "stdout", "stderr"):
                if getattr(replay, field) != getattr(result, field):
                    return "FAIL", f"{' '.join(mode)} differs from functional mode ({field})"
    return "PASS", ""


def run_suite(args):
    isa = args.riscv_tests / "isa"
    sources = sorted((isa / "rv32ui").glob("*.S"))
    if not sources or not (isa / "macros/scalar/test_macros.h").is_file():
        raise ValueError(f"rv32ui sources or scalar macros missing in {isa}")
    args.out.mkdir(parents=True, exist_ok=True)

    print(f"{'Test':<24} Result", flush=True)
    counts = {"PASS": 0, "FAIL": 0, "SKIP": 0}
    for source in sources:
        name = source.stem
        elf = args.out / f"rv32ui-p-{name}"
        arch = "rv32i_zifencei" if name == "fence_i" else "rv32i"
        build = subprocess.run(
            [args.cc, f"-march={arch}", "-mabi=ilp32", "-mno-relax", "-nostdlib",
             "-static", "-I", REFERENCE, "-I", isa / "macros/scalar",
             "-T", PROJECT / "examples/c/link.ld", "-o", elf, source],
            capture_output=True, text=True,
        )
        if build.returncode:
            status, detail = "FAIL", f"build failed\n{build.stderr.rstrip()}"
        elif name in SKIPPED:
            status, detail = "SKIP", SKIPPED[name]
        else:
            try:
                status, detail = run_test(args, elf)
            except subprocess.TimeoutExpired as error:
                status, detail = "FAIL", f"simulator timed out ({error.cmd})"
        counts[status] += 1
        print(f"{elf.name:<24} {status}" + (f"  {detail}" if detail else ""), flush=True)

    print("\n" + ", ".join(f"{count} {label}" for label, count in counts.items()))
    return int(counts["FAIL"] != 0 or counts["PASS"] == 0)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("riscv_tests", type=Path, help="path to the upstream checkout")
    parser.add_argument("--sim", type=Path, default=PROJECT / "build/rv32sim")
    parser.add_argument("--out", type=Path, default=PROJECT / "build/reference/rv32ui")
    parser.add_argument("--cc", default="riscv64-unknown-elf-gcc")
    parser.add_argument(
        "--compare-pipeline", action="store_true",
        help="compare functional results with all six pipeline configurations",
    )
    args = parser.parse_args()
    try:
        return run_suite(args)
    except (OSError, ValueError) as error:
        print(error, file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
