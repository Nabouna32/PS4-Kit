#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Compile and exercise the real TLS registry, optionally compile an Orbis object."""
import argparse
from pathlib import Path
import subprocess
import tempfile

LLVM_MAJOR = dict(line.split("=", 1) for line in (Path(__file__).resolve().parents[1] / "toolchain/orbis-runtime.lock").read_text().splitlines() if line)["LLVM_VERSION"].split(".")[0]

ROOT = Path(__file__).resolve().parents[1]


def run(*args):
    return subprocess.check_output(args, stderr=subprocess.STDOUT,
                                   text=True, timeout=30)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--host-cc", default=f"clang-{LLVM_MAJOR}")
    parser.add_argument("--openorbis", type=Path)
    parser.add_argument("--overlay", type=Path)
    args = parser.parse_args()
    if bool(args.openorbis) != bool(args.overlay):
        parser.error("--openorbis and --overlay are required together")
    source = str(ROOT / "runtime/ps4_thread_dtors.c")
    test = str(ROOT / "toolchain/test-thread-dtors.c")
    with tempfile.TemporaryDirectory(prefix="kit-tls-") as directory:
        path = Path(directory)
        host = str(path / "tls-test")
        flags = ["-std=c11", "-Wall", "-Wextra", "-Werror"]
        wrap = [f"-Wl,--wrap={name}" for name in
                ("malloc", "free", "pthread_once", "pthread_key_create",
                 "pthread_setspecific")]
        run(args.host_cc, *flags, "-pthread", source, test, *wrap, "-o", host)
        for scenario in ("normal", "reentrant", "reentrant-set-clear", "pthread-exit",
                         "once", "key", "alloc", "set"):
            output = run(host, scenario)
            if scenario == "reentrant-set-clear" and "retry deferred" not in output:
                raise RuntimeError("Failed pthread_setspecific cleanup was not reported")
            print(f"PASS host: {scenario}", flush=True)
        if args.openorbis:
            if not (args.openorbis / "include/pthread.h").is_file():
                parser.error("Missing OpenOrbis pthread.h")
            if not args.overlay.is_dir():
                parser.error("Missing kit overlay")
            obj = str(path / "thread_dtors.o")
            run(f"clang-{LLVM_MAJOR}", *flags, "--target=x86_64-pc-freebsd12-elf",
                "-D_GNU_SOURCE", "-D__PS4__", "-D__ORBIS__", "-D__OPENORBIS__",
                "-fshort-wchar", "-fPIC", "-march=btver2",
                "--sysroot=" + str(args.openorbis.resolve()),
                "-isystem", str(args.overlay.resolve()),
                "-isystem", str((args.openorbis / "include").resolve()),
                "-c", source, "-o", obj)
            header = run(f"llvm-readelf-{LLVM_MAJOR}", "-h", obj)
            if "FreeBSD" not in header or "REL (Relocatable file)" not in header:
                raise RuntimeError("Not a FreeBSD ELF relocatable object")
            print("PASS Orbis C object (not linked or executed)", flush=True)


if __name__ == "__main__":
    main()
