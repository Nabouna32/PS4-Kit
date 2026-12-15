#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Qualify an ordinary ELF link with the locked OpenOrbis C interfaces.

No packaging or execution on a console is performed.
"""
import argparse
import importlib.util
import json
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


runtime = load("qualify_runtime", "qualify-kodi-runtime.py")
prepare = load("prepare_runtime", "prepare-kodi-runtime.py")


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
            ["llvm-ar-22", "p", str(base / "lib/libc.a"), name + ".lo"], timeout=30))
        if runtime.run("llvm-nm-22", "--undefined-only", str(obj)).strip():
            raise ValueError(f"Unexpected external dependency in {name}")
        renamed = output / (name + "-host.o")
        runtime.run("llvm-objcopy-22", "--redefine-sym", f"{name}=orbis_test_{name}",
                    str(obj), str(renamed))
        results[name] = runtime.digest(obj)
        objects.append(renamed)
    host = output / "wide-host-test"
    runtime.run("clang-22", "-std=c11", "-Wall", "-Wextra", "-Werror",
                str(HERE / "test-kodi-wide.c"), *map(str, objects), "-o", str(host))
    runtime.run(str(host))
    return {"status": "HOST_PURE_FUNCTION_TEST_PASSED", "object_sha256": results}


def qualify(workspace, kodi, archive, output):
    output.mkdir(exist_ok=False)
    lock = prepare.lock_fields()
    base = output / "openorbis-link-inputs"
    identities = extract_inputs(archive, base, lock["OPENORBIS_SHA256"])
    probe_dir = output / "runtime"
    evidence = runtime.qualify(workspace, kodi, probe_dir)
    clock_lock = json.loads((HERE / "kodi-clock-runtime.lock.json").read_text())
    if evidence["archives"] != clock_lock["archives"] or evidence["prepared"] != clock_lock["prepared_runtime"]:
        raise ValueError("LLVM runtime archives differ from the qualified build")
    wide = check_wide_functions(base, output)
    libraries = workspace / "sysroot/lib"
    core = probe_dir / "kit-runtime.o"
    defined = symbols(runtime.run("llvm-nm-22", "--defined-only", "--extern-only",
                                  "--format=posix", str(core)))
    wraps = sorted(n.removeprefix("__wrap_") for n in defined if n.startswith("__wrap_"))
    providers = {
        name: symbols(runtime.run("llvm-nm-22", "--dynamic", "--defined-only",
                                  "--extern-only", "--format=posix", str(base / "lib" / name)))
        for name in INTERFACES
    }
    results = {}
    for name, sources in (("abi", ("main.cpp.o", "abi_peer.cpp.o", "abi_c.c.o")),
                          ("tls", ("tls_destructor.cpp.o",))):
        target = output / (name + ".elf")
        runtime.run(
            "ld.lld-22", "-m", "elf_x86_64", "-pie", "--no-undefined",
            "--script", str(base / "link.x"), "--eh-frame-hdr", "-L" + str(base / "lib"),
            *[f"--wrap={fn}" for fn in wraps], "-o", str(target),
            str(base / "lib/crt1.o"), *[str(probe_dir / f) for f in sources],
            str(core), str(probe_dir / "registry.o"), str(probe_dir / "heap.o"),
            "--start-group", *[str(libraries / n) for n in runtime.LIBRARIES],
            *[str(base / "lib" / n) for n in C_ARCHIVES],
            "-lkernel", "-lSceLibcInternal", "-lSceSystemService", "--end-group")
        header = runtime.run("llvm-readelf-22", "-h", str(target))
        if "ELF64" not in header or "DYN (Shared object file)" not in header or "X86-64" not in header:
            raise ValueError("Unexpected ELF identity")
        dynamic = runtime.run("llvm-readelf-22", "-d", str(target))
        if "PIE" not in dynamic:
            raise ValueError("Expected a position-independent ELF")
        needed = dynamic_needed(dynamic)
        imports = symbols(runtime.run("llvm-nm-22", "--dynamic", "--undefined-only",
                                      "--format=posix", str(target)))
        if any("sceKernelJitCreate" in n or "__cxa_thread_atexit" in n for n in imports):
            raise ValueError("Unexpected nonstandard mapping or unresolved TLS import")
        mapped = import_map(imports, providers)
        segments = runtime.run("llvm-readelf-22", "-lW", str(target))
        tls = [line.strip() for line in segments.splitlines() if line.strip().startswith("TLS ")]
        if len(tls) != 1:
            raise ValueError("Expected one TLS program header")
        results[name] = {"status": "ELF_LINKED_NOT_EXECUTED", "sha256": runtime.digest(target),
                         "needed": needed, "dynamic_import_count": len(imports),
                         "strong_import_count": sum(t not in ("w", "v") for t in imports.values()),
                         "import_providers": mapped, "tls_program_header": tls[0]}
    return {"schema_version": 1, "runtime": evidence, "openorbis_inputs": identities,
            "wide_functions": wide, "elf_links": results, "packaging": "NOT_PERFORMED",
            "hardware_execution": "NOT_PERFORMED"}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--workspace", type=Path, required=True)
    parser.add_argument("--kodi", type=Path, required=True)
    parser.add_argument("--openorbis-archive", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    try:
        result = qualify(args.workspace.resolve(), args.kodi.resolve(),
                         args.openorbis_archive.resolve(), args.output.absolute())
    except (OSError, ValueError, tarfile.TarError, subprocess.SubprocessError) as error:
        parser.exit(1, f"ELF qualification failed: {error}\n")
    print(json.dumps(result, indent=2))
