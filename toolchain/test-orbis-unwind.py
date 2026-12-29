#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Exercise the actual x86-64 Orbis archive in a Linux exception harness."""
import argparse
from pathlib import Path
import subprocess
import tempfile

LLVM_MAJOR = dict(line.split("=", 1) for line in (Path(__file__).resolve().parent / "orbis-runtime.lock").read_text().splitlines() if line)["LLVM_VERSION"].split(".")[0]

BOUNDS = {"__eh_frame_start", "__eh_frame_end",
          "__eh_frame_hdr_start", "__eh_frame_hdr_end"}


def verify(archive):
    raw = subprocess.check_output([f"llvm-nm-{LLVM_MAJOR}", "-u", archive], text=True)
    symbols = set(raw.split())
    if not BOUNDS <= symbols or "dl_iterate_phdr" in symbols:
        raise ValueError("Unexpected unwind section discovery")
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        source = root / "probe.cpp"
        source.write_text("""
static volatile int destroyed;
struct Guard { ~Guard() { ++destroyed; } };
__attribute__((noinline)) void fail() { throw 24; }
__attribute__((noinline)) void nested() { Guard guard; fail(); }
int main() {
  try { nested(); }
  catch (int value) { return value == 24 && destroyed == 1 ? 0 : 1; }
  return 2;
}
""")
        args = []
        for section in (".eh_frame", ".eh_frame_hdr"):
            symbol = "__" + section[1:]
            args.extend([f"-Wl,--defsym={symbol}_start=ADDR({section})",
                         f"-Wl,--defsym={symbol}_end=ADDR({section})+SIZEOF({section})"])
        exe = root / "probe"
        subprocess.run(["g++", "-O2", "-no-pie", "-static-libstdc++", source,
                        "-Wl,--whole-archive", archive, "-Wl,--no-whole-archive",
                        "-Wl,--eh-frame-hdr", *args, "-o", exe], check=True)
        subprocess.run([exe], cwd=root, check=True, timeout=10)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    verify(parser.parse_args().archive.resolve(strict=True))
