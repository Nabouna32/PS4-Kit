#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Qualifier la liaison ELF du runtime candidat, sans exécuter sur PS4."""
import argparse
from pathlib import Path
import tempfile
import subprocess
import re

import link_tools as link
import runtime_tools as runtime

KIT = Path(__file__).resolve().parents[1]
PROBE = r"""
#include <chrono>
#include <filesystem>
#include <stdexcept>
#include <string>
static_assert(sizeof(wchar_t) == 2);
struct State { std::string text{"PS4"}; ~State() { text.clear(); } };
thread_local State state;
int main(int argc, char**) {
    auto before = std::chrono::steady_clock::now();
    std::filesystem::path path{state.text};
    try {
        if (argc > 1) throw std::runtime_error(path.string());
    } catch (const std::exception& error) {
        return error.what()[0];
    }
    return std::chrono::steady_clock::now() >= before && !path.empty() ? 0 : 1;
}
"""


def verify_autolink(workspace):
    cache = (workspace / "build/libcxx/CMakeCache.txt").read_text().splitlines()
    if not any(line.startswith("LIBCXX_HAS_RT_LIB:") and line.endswith("=OFF") for line in cache):
        raise ValueError("Contrat librt Orbis non sélectionné")
    if "LIBUNWIND_IS_BAREMETAL:BOOL=ON" not in cache:
        raise ValueError("Mode unwind Orbis statique absent")
    for name in runtime.LIBRARIES:
        archive = workspace / "sysroot/lib" / name
        text = runtime.run(f"llvm-readelf-{runtime.LLVM_MAJOR}", "-p", ".deplibs", str(archive))
        libs = re.findall(r"^\s*\[\s*[0-9a-f]+\s*\]\s*(\S+)\s*$", text, re.MULTILINE)
        if not set(libs) <= {"pthread"}:
            raise ValueError(f"Autolink incompatible dans {name} : {libs}")
        print(f"{name} : {len(libs)} dépendances automatiques autorisées, aucune librt")


def qualify(workspace):
    base = workspace / "base"
    sysroot = workspace / "sysroot"
    inputs = workspace / "c-inputs"
    version = runtime.LLVM_MAJOR
    flags = ["--target=x86_64-pc-freebsd12-elf", "-D_GNU_SOURCE", "-D__PS4__",
             "-D__ORBIS__", "-D__OPENORBIS__", "-fPIC", "-funwind-tables",
             "-march=btver2", "-fshort-wchar", f"--sysroot={base}",
             "-isystem", str(sysroot / "libc-overlay"), "-isystem", str(base / "include"),
             f"-ffile-prefix-map={workspace}=/ps4-kit-orbis-runtime", f"-ffile-prefix-map={KIT}=/ps4-kit"]
    with tempfile.TemporaryDirectory(prefix="abi-", dir=workspace) as temp:
        output = Path(temp)
        probe = output / "probe.cpp"
        probe.write_text(PROBE)
        def compile(source, name, cpp, extra=()):
            compiler = f"clang++-{version}" if cpp else f"clang-{version}"
            dialect = ["-std=c++20", "-nostdinc++", "-isystem", str(sysroot / "include/c++/v1")] if cpp else ["-std=gnu11"]
            dest = output / name
            runtime.run(compiler, *dialect, *flags, "-O2", *extra, "-c", str(source), "-o", str(dest))
            runtime.read_elf(dest)
            return dest
        objects = [
            compile(probe, "probe.o", True),
            compile(KIT / "runtime/ps4_runtime.cpp", "core.o", True, ("-DPS4_KIT_STANDARD_EXEC_MMAP=1",)),
            compile(KIT / "runtime/ps4_thread_dtors.c", "registry.o", False),
            compile(KIT / "runtime/ps4_dlmalloc.c", "heap.o", False),
        ]
        defs = link.symbols(runtime.run(f"llvm-nm-{version}", "--defined-only", "--extern-only",
                                         "--format=posix", str(objects[1])))
        wraps = sorted(n.removeprefix("__wrap_") for n in defs if n.startswith("__wrap_"))
        elf = output / "runtime.elf"
        runtime.run(f"ld.lld-{version}", "-m", "elf_x86_64", "-pie", "--no-undefined",
                    "--script", str(inputs / "link.x"), "--eh-frame-hdr", "-L" + str(inputs / "lib"),
                    *[f"--wrap={fn}" for fn in wraps], "-o", str(elf), str(inputs / "lib/crt1.o"),
                    *map(str, objects), "--start-group",
                    *[str(sysroot / "lib" / n) for n in runtime.LIBRARIES],
                    "-lc", "-lm", "-lpthread", "-ldl", "-lclang_rt.builtins-x86_64",
                    "-lkernel", "-lSceLibcInternal", "-lSceSystemService", "--end-group")
        header = runtime.run(f"llvm-readelf-{version}", "-h", str(elf))
        if not all(token in header for token in ("ELF64", "DYN (Shared object file)", "X86-64")):
            raise ValueError("Identité ELF du runtime invalide")
        dynamic = runtime.run(f"llvm-readelf-{version}", "-d", str(elf))
        imports = link.dynamic_needed(dynamic)
        if not set(imports) <= set(link.INTERFACES):
            raise ValueError(f"Bibliothèques dynamiques inattendues : {imports}")
        print(f"Liaison runtime Orbis : chrono, wchar16, TLS, exceptions, filesystem ; imports {sorted(imports)}")
        print(f"SHA256 ELF : {runtime.digest(elf)} ; exécution non réalisée")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("workspace", type=Path)
    parser.add_argument("--autolink-only", action="store_true")
    args = parser.parse_args()
    try:
        workspace = args.workspace.resolve(strict=True)
        verify_autolink(workspace)
        if not args.autolink_only:
            qualify(workspace)
    except subprocess.CalledProcessError as error:
        print(error.stdout or error.stderr or str(error))
        parser.exit(error.returncode, "Qualification runtime en échec.\n")
