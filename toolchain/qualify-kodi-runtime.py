#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Compile Kodi's existing ABI probes and inspect a relocatable runtime link.

This is deliberately not an executable link, packaging or a hardware test.
"""
import argparse
import hashlib
import importlib.util
import json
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


def qualify(workspace, kodi, sdk, output):
    run("python3", "-B", str(HERE / "prepare-kodi-runtime.py"), "verify",
        "--output", str(workspace))
    if run("git", "-C", str(kodi), "status", "--porcelain", "--",
           "probes/abi", "probes/common", "toolchain/qa/abi-layout.py",
           "docs/evidence/ps4-kit-headers.json").strip():
        raise ValueError("Kodi ABI probe inputs are modified")
    if run("git", "status", "--porcelain", "--", "runtime", "toolchain").strip():
        raise ValueError("Kit runtime inputs are modified")
    run("python3", str(sdk / "bin/verify-kodi-sdk.py"))
    output.mkdir(exist_ok=False)
    kit_commit = run("git", "rev-parse", "HEAD").strip()
    kodi_commit = run("git", "-C", str(kodi), "rev-parse", "HEAD").strip()
    base = workspace / "base"
    sysroot = workspace / "sysroot"
    libs = {name: {"sha256": digest(sysroot / "lib" / name),
                   "bytes": (sysroot / "lib" / name).stat().st_size,
                   "orbis_objects": read_elf(sysroot / "lib" / name)}
            for name in LIBRARIES}
    build_id = hashlib.sha256(json.dumps(
        {"kit": kit_commit, "kodi": kodi_commit, "libraries": libs},
        sort_keys=True).encode()).hexdigest()
    flags = ["--target=x86_64-pc-freebsd12-elf", "-D_GNU_SOURCE",
             "-D__PS4__", "-D__ORBIS__", "-D__OPENORBIS__", "-fPIC",
             "-funwind-tables", "-march=btver2", "-fshort-wchar",
             "--sysroot=" + str(base), "-isystem", str(sysroot / "libc-overlay"),
             "-isystem", str(base / "include")]
    flags += [f"-ffile-prefix-map={workspace}=/ps4-kit-kodi-runtime",
              f"-ffile-prefix-map={KIT}=/ps4-kit", f"-ffile-prefix-map={kodi}=/kodi-ps4"]
    cxx = ["-nostdinc++", "-isystem", str(sysroot / "include/c++/v1"), *flags]
    probe_flags = ["-DEXPECT_ORBIS_ABI=1", f'-DPROBE_BUILD_ID="{build_id}"',
                   "-D_POSIX_C_SOURCE=200809L", "-Wall", "-Wextra",
                   "-Wpedantic", "-Werror"]

    def compile_source(source, name, extra, cxx_standard="c++17", c_standard="c11"):
        cpp = source.suffix == ".cpp"
        path = output / name
        run("clang++-22" if cpp else "clang-22",
            *(cxx if cpp else flags),
            "-std=" + (cxx_standard if cpp else c_standard),
            *extra, "-c", str(source), "-o", str(path))
        read_elf(path)
        return path

    probes = {name: compile_source(kodi / "probes/abi" / name,
                                   name + ".o", probe_flags)
              for name in ("abi_c.c", "abi_peer.cpp", "main.cpp", "tls_destructor.cpp")}
    core = compile_source(KIT / "runtime/ps4_runtime.cpp", "kit-runtime.o",
                          ["-O2", "-DPS4_KIT_STANDARD_EXEC_MMAP=1"], "c++20")
    exit_wrap = verify_exit_wrap(sdk, core, output)
    registry = compile_source(KIT / "runtime/ps4_thread_dtors.c", "registry.o",
                              ["-Wall", "-Wextra", "-Werror"])
    heap = compile_source(KIT / "runtime/ps4_dlmalloc.c", "heap.o",
                          ["-O2"], c_standard="gnu11")
    core_symbols = run("llvm-nm-22", str(core))
    if any(name in core_symbols for name in ("sceKernelJitCreate",
                                            "ps4_exec_probe",
                                            "ps4_jit_in_system_pool")):
        raise ValueError("Nonstandard executable-mapping API in Kodi profile")

    spec = importlib.util.spec_from_file_location(
        "abi_layout", kodi / "toolchain/qa/abi-layout.py")
    abi = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(abi)
    fields = []
    for name, section in (("abi_c.c", ".probe_abi_c"), ("abi_peer.cpp", ".probe_abi_cpp")):
        raw = output / (name + ".section")
        run("llvm-objcopy-22", "--dump-section", section + "=" + str(raw),
            str(probes[name]), str(output / (name + ".copy.o")))
        fields.append(abi.decode(raw.read_bytes()))
    reference = json.loads((kodi / "docs/evidence/ps4-kit-headers.json").read_text())
    if fields[0] != fields[1] or fields[0] != reference["reference"]["fields"]:
        raise ValueError("C/C++ or reference ABI fields differ")
    if len(fields[0]) != 24 or fields[0]["wchar_size"] != 2:
        raise ValueError("Unexpected ABI field count or wchar_t size")
    tls_archive = run("llvm-nm-22", "-A", str(sysroot / "lib/libc++abi.a"))
    if not any(line.endswith(" T __cxa_thread_atexit") for line in tls_archive.splitlines()):
        raise ValueError("Compiler-facing TLS definition missing")
    if not any(line.strip().endswith("U __cxa_thread_atexit_impl")
               for line in tls_archive.splitlines()):
        raise ValueError("Strong kit TLS import missing")

    results = {}
    for name, source_names in (("abi", ("main.cpp", "abi_peer.cpp", "abi_c.c")),
                               ("tls", ("tls_destructor.cpp",))):
        target = output / (name + ".relocatable.o")
        run("ld.lld-22", "-r", "-o", str(target),
            *[str(probes[n]) for n in source_names], str(core), str(registry), str(heap),
            "--start-group", *[str(sysroot / "lib" / n) for n in LIBRARIES],
            "--end-group")
        read_elf(target)
        undefined = sorted(line.strip() for line in
                           run("llvm-nm-22", "--undefined-only", str(target)).splitlines()
                           if line.strip())
        if any("__cxa_thread_atexit" in line for line in undefined):
            raise ValueError("TLS registration symbols remain unresolved")
        (output / (name + "-undefined.txt")).write_text("\n".join(undefined) + "\n")
        results[name] = {"status": "RELOCATABLE_LINK_ONLY", "sha256": digest(target),
                         "undefined_count": len(undefined),
                         "undefined_symbols": undefined}
    return {"schema_version": 3, "kit_commit": kit_commit, "kodi_commit": kodi_commit,
            "compiler": run("clang-22", "--version").splitlines()[0],
            "prepared": json.loads((workspace / "prepared.json").read_text()),
            "archives": libs, "abi_fields": fields[0], "abi_reference_match": True,
            "kit_core": "COMPILED", "heap": "COMPILED",
            "runtime_profile": "STANDARD_EXEC_MMAP",
            "tls_symbols_resolved": True, "exit_wrap": exit_wrap,
            "relocatable_links": results, "executable_link": "NOT_PERFORMED",
            "hardware_execution": "NOT_PERFORMED"}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--workspace", type=Path, required=True)
    parser.add_argument("--kodi", type=Path, required=True)
    parser.add_argument("--sdk", type=Path, required=True,
                        help="Verified PS4 Kit SDK export containing OpenOrbis libc.a")
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    try:
        result = qualify(args.workspace.resolve(), args.kodi.resolve(),
                         args.sdk.resolve(strict=True), args.output.absolute())
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        parser.exit(1, f"Runtime qualification failed: {error}\n")
    print(json.dumps(result, indent=2))
