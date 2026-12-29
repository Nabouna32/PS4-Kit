#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Qualify an ordinary ELF link with the locked OpenOrbis C interfaces.

No packaging or execution on a console is performed.
"""
import importlib.util
from pathlib import Path
import re
import subprocess
import tarfile

HERE = Path(__file__).resolve().parent
KIT = HERE.parent
C_ARCHIVES = ("libc.a", "libm.a", "libpthread.a", "libdl.a",
              "libclang_rt.builtins-x86_64.a")
INTERFACES = ("libkernel.so", "libSceLibcInternal.so", "libSceSystemService.so")
INPUTS = ("link.x", "lib/crt1.o", *("lib/" + n for n in C_ARCHIVES + INTERFACES))
PREFIX = "OpenOrbis/PS4Toolchain/"


def load(name, file):
    spec = importlib.util.spec_from_file_location(name, HERE / file)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


runtime = load("qualify_runtime", "runtime_tools.py")
prepare = load("prepare_runtime", "prepare-runtime.py")


def extract_inputs(archive, output, expected):
    if runtime.digest(archive) != expected:
        raise ValueError("OpenOrbis archive SHA-256 mismatch")
    output.mkdir(exist_ok=False)
    wanted = {PREFIX + name: name for name in INPUTS}
    seen = set()
    with tarfile.open(archive, "r|gz") as source:
        for member in source:
            if member.name not in wanted:
                continue
            name = wanted[member.name]
            if not member.isfile() or name in seen:
                raise ValueError(f"Unexpected or duplicate SDK input: {name}")
            target = output / name
            target.parent.mkdir(parents=True, exist_ok=True)
            with target.open("xb") as stream:
                stream.write(source.extractfile(member).read())
            seen.add(name)
    if seen != set(INPUTS):
        raise ValueError("Missing SDK inputs: " + ", ".join(sorted(set(INPUTS) - seen)))
    return {name: runtime.digest(output / name) for name in INPUTS}


def symbols(text):
    result = {}
    for line in text.splitlines():
        fields = line.split()
        if not fields:
            continue
        if len(fields) < 2 or len(fields[1]) != 1:
            raise ValueError("Unexpected llvm-nm symbol format")
        result[fields[0]] = fields[1]
    return result


def dynamic_needed(text):
    needed = re.findall(r"Shared library: \[([^\]]+)\]", text)
    if set(needed) != set(INTERFACES) or len(needed) != len(INTERFACES):
        raise ValueError(f"Unexpected dynamic dependencies: {needed}")
    if re.search(r"\((RPATH|RUNPATH)\)", text):
        raise ValueError("Unexpected runtime search path")
    return needed


def import_map(imports, providers):
    matches = {name: sorted(lib for lib, names in providers.items() if name in names)
               for name in imports}
    missing = [name for name, kind in imports.items()
               if not matches[name] and kind not in ("w", "v")]
    if missing:
        raise ValueError("Unresolved strong dynamic imports: " + ", ".join(sorted(missing)))
    return matches


def check_wide_functions(base, output):
    # Pure x86-64 routines only: reject any external dependency before the
    # host fixture links renamed copies of these archived objects.
    results = {}
    objects = []
    for name in ("wcslen", "wmemcpy", "wmemcmp"):
        obj = output / (name + ".o")
        obj.write_bytes(subprocess.check_output(
            [f"llvm-ar-{runtime.LLVM_MAJOR}", "p", str(base / "lib/libc.a"), name + ".lo"], timeout=30))
        if runtime.run(f"llvm-nm-{runtime.LLVM_MAJOR}", "--undefined-only", str(obj)).strip():
            raise ValueError(f"Unexpected external dependency in {name}")
        renamed = output / (name + "-host.o")
        runtime.run(f"llvm-objcopy-{runtime.LLVM_MAJOR}", "--redefine-sym", f"{name}=orbis_test_{name}",
                    str(obj), str(renamed))
        results[name] = runtime.digest(obj)
        objects.append(renamed)
    host = output / "wide-host-test"
    runtime.run(f"clang-{runtime.LLVM_MAJOR}", "-std=c11", "-Wall", "-Wextra", "-Werror",
                str(HERE / "test-orbis-wide.c"), *map(str, objects), "-o", str(host))
    runtime.run(str(host))
    return {"status": "HOST_PURE_FUNCTION_TEST_PASSED", "object_sha256": results}


if __name__ == "__main__":
    import argparse
    parser = argparse.ArgumentParser(description="Extract pinned OpenOrbis link inputs")
    parser.add_argument("--openorbis-archive", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    extract_inputs(args.openorbis_archive, args.output, prepare.lock_fields()["OPENORBIS_SHA256"])
