#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Compile the local SDK objects twice and check the isolated filesystem entry points."""
import argparse
import os
from pathlib import Path
import subprocess
import struct
import sys
import tempfile

LLVM_MAJOR = dict(line.split("=", 1) for line in (Path(__file__).resolve().parents[1] / "toolchain/orbis-runtime.lock").read_text().splitlines() if line)["LLVM_VERSION"].split(".")[0]

tool = Path(__file__).with_name("export-sdk.py")
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--sdk", type=Path, required=True)
sdk = parser.parse_args().sdk.resolve(strict=True)
token = os.environ.get("PS4_KIT_DISK_FD")
inherited = () if token is None else (int(token),)
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    # Force a compiler failure before retrying the exact same destination.
    compiler = root / f"clang++-{LLVM_MAJOR}"
    compiler.write_text('#!/bin/sh\ntouch "$FAIL_MARKER"\nexit 1\n')
    compiler.chmod(0o700)
    failure = subprocess.run([sys.executable, "-B", tool, "runtime", "--sdk", sdk,
                              "--output", root / "a"], pass_fds=inherited, capture_output=True,
                             env=dict(os.environ, FAIL_MARKER=str(root / "failed"),
                                      PATH=str(root) + os.pathsep + os.environ["PATH"]))
    if not failure.returncode or not (root / "failed").exists():
        sys.exit("Compiler failure not exercised")
    if (root / "a").exists() or list(root.glob(".kit-runtime-*")):
        sys.exit("Partial runtime output after compilation failure")
    for name in ("a", "b"):
        subprocess.run([sys.executable, "-B", tool, "runtime", "--sdk", sdk,
                        "--output", root / name], pass_fds=inherited, check=True)
    for obj in ("kit-core.o", "kit-heap.o", "kit-registry.o", "ps4_net.o", "ps4_statvfs.o",
                "libps4kit-presenter.a"):
        if (root / "a/lib" / obj).read_bytes() != (root / "b/lib" / obj).read_bytes():
            sys.exit(f"Non-reproducible runtime object: {obj}")
    script = root / "a/link.x"
    if script.read_bytes() != (root / "b/link.x").read_bytes():
        sys.exit("Non-reproducible linker script")
    subprocess.run([f"clang-{LLVM_MAJOR}", "--target=x86_64-pc-freebsd12-elf", "-fdata-sections",
                    "-x", "c", "-", "-c", "-o", root / "tls.o"], check=True,
                   input=b"_Thread_local char ready = 1; _Thread_local char buffer[43];")
    elf = root / "tls.elf"
    subprocess.run([f"ld.lld-{LLVM_MAJOR}", "-pie", "-e", "0", "-T", script, root / "tls.o",
                    "-o", elf], check=True)
    data = elf.read_bytes()
    start, = struct.unpack_from("<Q", data, 32)
    size, count = struct.unpack_from("<HH", data, 54)
    headers = [struct.unpack_from("<IIQQQQQQ", data, start + size * i) for i in range(count)]
    tls, = [h for h in headers if h[0] == 7]
    _, _, offset, address, _, filesz, memsz, alignment = tls
    if (alignment != 32 or memsz < 44 or filesz < 1 or filesz > memsz
            or any(value % 32 for value in (offset, address, memsz)) or data[offset] != 1):
        sys.exit(f"Invalid Orbis PT_TLS: {tls}")
    print("PASS PT_TLS")
    symbols = subprocess.check_output([f"llvm-nm-{LLVM_MAJOR}", "--defined-only", "--extern-only",
                                       root / "a/lib/ps4_statvfs.o"], text=True)
    if {line.split()[-1] for line in symbols.splitlines()} != {"__wrap_statvfs", "__wrap_fstatvfs"}:
        sys.exit("Unexpected filesystem exports")
    if subprocess.run([sys.executable, "-B", tool, "runtime", "--sdk", sdk,
                       "--output", root / "a"], pass_fds=inherited, capture_output=True).returncode == 0:
        sys.exit("Overwrote previous output")
print("Local runtime: five stable objects, VideoOut archive and two isolated statvfs exports")
