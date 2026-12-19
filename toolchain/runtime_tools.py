#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""ELF and startup checks shared by PS4 Kit tools."""
import hashlib
import re
from pathlib import Path
import subprocess

HERE = Path(__file__).resolve().parent
KIT = HERE.parent
LIBRARIES = ("libc++.a", "libc++abi.a", "libunwind.a")


def run(*args, cwd=KIT):
    return subprocess.check_output(args, cwd=cwd, text=True,
                                   stderr=subprocess.STDOUT, timeout=60)


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def read_elf(path):
    header = run("llvm-readelf-22", "-h", str(path))
    count = header.count("REL (Relocatable file)")
    if not count or header.count("ELF64") != count or header.count("FreeBSD") != count:
        raise ValueError(f"Unexpected ELF identity: {path.name}")
    return count


def verify_exit_wrap(sdk, runtime_object, output):
    runtime_symbols = run("llvm-nm-22", str(runtime_object))
    if not any(line.split()[-2:] == ["T", "__wrap_exit"]
               for line in runtime_symbols.splitlines() if len(line.split()) >= 2):
        raise ValueError("Compiled runtime does not define __wrap_exit")
    if not any(line.split()[-2:] == ["T", "ps4_kit_exit"]
               for line in runtime_symbols.splitlines() if len(line.split()) >= 2):
        raise ValueError("Compiled runtime does not define ps4_kit_exit")

    libc = sdk / "lib/libc.a"
    if not libc.is_file():
        raise ValueError(f"OpenOrbis libc archive is missing: {libc}")
    member = "__libc_start_main.lo"
    startup_bytes = subprocess.check_output(
        ["llvm-ar-22", "p", str(libc), member], cwd=KIT, timeout=60)
    startup = output / "libc-start.o"
    startup.write_bytes(startup_bytes)
    startup_header = run("llvm-readelf-22", "-h", str(startup))
    if "ELF64" not in startup_header or "REL (Relocatable file)" not in startup_header:
        raise ValueError("OpenOrbis CRT startup member is not an ELF64 relocatable object")
    before = run("llvm-nm-22", "--undefined-only", str(startup)).split()
    if "exit" not in before:
        raise ValueError("OpenOrbis __libc_start_main does not reference exit")

    wrapped = output / "libc-start-wrapped.o"
    run("ld.lld-22", "-r", "--wrap=exit", "-o", str(wrapped), str(startup))
    wrapped_header = run("llvm-readelf-22", "-h", str(wrapped))
    if "ELF64" not in wrapped_header or "REL (Relocatable file)" not in wrapped_header:
        raise ValueError("Wrapped CRT startup is not an ELF64 relocatable object")
    after = run("llvm-nm-22", "--undefined-only", str(wrapped)).split()
    if "__wrap_exit" not in after or "exit" in after:
        raise ValueError("Linker --wrap=exit did not redirect the CRT exit reference")

    cmake = (KIT / "ps4-kit.cmake").read_text()
    def wrapped_symbols(variable):
        match = re.search(rf"set\({variable}\s+(.*?)\)", cmake, re.DOTALL)
        if not match:
            raise ValueError(f"Missing {variable} in ps4-kit.cmake")
        return match.group(1).split()
    if "exit" in wrapped_symbols("PS4_KIT_WRAPS"):
        raise ValueError("exit must not wrap generic SDK probe executables")
    if "exit" not in wrapped_symbols("PS4_KIT_APP_WRAPS"):
        raise ValueError("Application linker flags do not wrap exit")

    source = (KIT / "runtime/ps4_runtime.cpp").read_text()
    for required in ("void __wrap_exit(int status)", "ps4_kit_exit(status)",
                     "if (g_exitEndsProcessOnly)", "_exit(status)",
                     'sceSystemServiceLoadExec("exit", nullptr)'):
        if required not in source:
            raise ValueError(f"Exit contract source is missing: {required}")
    return {"crt_member": member, "crt_osabi": "System V (OpenOrbis input object)",
            "crt_undefined_before": "exit", "crt_undefined_after": "__wrap_exit",
            "runtime_wrapper_defined": True,
            "application_only": True, "execution": "NOT_PERFORMED"}
