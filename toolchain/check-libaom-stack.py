#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Observe explicit x86-64 stack reservations; not a bound on call chains."""
import re
import subprocess
import sys
from pathlib import Path

LLVM_MAJOR = dict(line.split("=", 1) for line in (Path(__file__).resolve().parents[1] / "toolchain/orbis-runtime.lock").read_text().splitlines() if line)["LLVM_VERSION"].split(".")[0]

if len(sys.argv) != 2:
    raise SystemExit("Usage: check-libaom-stack.py ARCHIVE")
archive = Path(sys.argv[1]).resolve(strict=True)
proc = subprocess.Popen(
    [f"llvm-objdump-{LLVM_MAJOR}", "-d", "--no-show-raw-insn",
     "--x86-asm-syntax=intel", str(archive)],
    stdout=subprocess.PIPE, text=True,
)
assert proc.stdout is not None
function = ""
reservations = []
dynamic = 0
for line in proc.stdout:
    match = re.match(r"^[0-9a-f]+ <([^>]+)>:", line)
    if match:
        function = match.group(1)
    match = re.search(r"\bsub\s+rsp,\s*(\S+)", line)
    if match:
        value = match.group(1)
        if re.fullmatch(r"0x[0-9a-f]+|[0-9]+", value):
            reservations.append((int(value, 0), function))
        else:
            dynamic += 1
if proc.wait() or not reservations:
    raise SystemExit("Audit de pile indisponible")
for size, name in sorted(reservations, reverse=True)[:5]:
    print(f"{size} octets : {name}")
print(f"{len(reservations)} reserves immediates ; {dynamic} ajustements non immediats")
if max(reservations)[0] > 128 * 1024:
    raise SystemExit("Reservation immediate de pile superieure a 128 Kio")
