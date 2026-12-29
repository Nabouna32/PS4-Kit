#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Observe the separation of AVX instructions from scalar/SSE objects."""
import re
import subprocess
import sys
from pathlib import Path

LLVM_MAJOR = dict(line.split("=", 1) for line in (Path(__file__).resolve().parents[1] / "toolchain/orbis-runtime.lock").read_text().splitlines() if line)["LLVM_VERSION"].split(".")[0]
if len(sys.argv) != 2:
    raise SystemExit("Usage: check-soxr-simd.py ARCHIVE")
archive = Path(sys.argv[1]).resolve(strict=True)
text = subprocess.check_output([f"llvm-objdump-{LLVM_MAJOR}", "-d", "--no-show-raw-insn",
    "--x86-asm-syntax=intel", str(archive)], text=True)
members = set()
avx = set()
current = ""
for line in text.splitlines():
    match = re.search(r"\(([^()]+\.c\.(?:o|obj))\):\s+file format", line)
    if match:
        current = match[1].split(".")[0]
        members.add(current)
    ins = re.match(r"^\s*[0-9a-f]+:\s+([a-z][a-z0-9]*)\b(.*)$", line)
    if ins:
        op, operands = ins.groups()
        if re.search(r"\bzmm\d+\b|\{k[0-7]\}", operands):
            raise SystemExit(f"Instruction AVX512 inattendue : {current} {op}")
        if op.startswith("v") and op not in ("verr", "verw"):
            avx.add(current)
expected = {"cr64s", "pffft64s", "util64s"}
if len(members) != 16 or avx != expected:
    raise SystemExit(f"Partition SIMD inattendue : {len(members)} objets, AVX {sorted(avx)}")
print(f"{len(members)} objets; AVX limite aux objets {', '.join(sorted(avx))}")
