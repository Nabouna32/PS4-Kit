#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Qualify the same VideoOut presenter on a simulated host and in an Orbis link.

No target executable is launched, packaged, or sent to a console.
"""
import argparse
import importlib.util
import json
import os
from pathlib import Path
import re
import subprocess
import tarfile

HERE = Path(__file__).resolve().parent
KIT = HERE.parents[1]
spec = importlib.util.spec_from_file_location("orbis_link", KIT / "toolchain/link_tools.py")
link = importlib.util.module_from_spec(spec)
spec.loader.exec_module(link)
run = link.runtime.run
digest = link.runtime.digest

SCENARIOS = (
    "compact-rgba",
    "fifo", "blank-timeout", "blank-error", "display-timeout", "display-complete", "sleep-error",
    "gpu-error", "gpu-timeout", "status-error", "status-after-gpu",
    "foreign-flip", "wrong-index", "wrong-serial", "count-gap", "submit-error", "drain",
    "close-error", "unmap-error", "release-error", "open-error", "allocate-error",
    "map-error", "map-uncertain", "register-error", "initial-owner",
    "initial-other-owner", "initial-pending", "owner-race", "invalid-source",
    "status-during-stop", "serial-limit",
)
SOURCES = ("presenter.h", "presenter.c", "videoout.h", "videoout.cpp", "test_videoout.cpp", "qualify.py")
INTERFACES = (*link.INTERFACES, "libSceVideoOut.so")


def require(ok, message):
    if not ok:
        raise ValueError(message)


def verify_inputs(runtime, inputs, archive, output):
    run("python3", "-B", str(KIT / "toolchain/prepare-runtime.py"),
        "verify", "--output", str(runtime))
    lock = link.prepare.lock_fields()
    require(digest(archive) == lock["OPENORBIS_SHA256"], "OpenOrbis archive differs")
    proof = json.loads((KIT / "toolchain/orbis-clock-runtime.lock.json").read_text())
    require(run(f"clang-{link.runtime.LLVM_MAJOR}", "--version").splitlines()[0] == proof["compiler"],
            "Target compiler differs from the qualified runtime")
    require(run(f"clang++-{link.runtime.LLVM_MAJOR}", "--version").splitlines()[0] == proof["compiler"],
            "Target C++ compiler differs from the qualified runtime")
    require(proof["schema_version"] == 3 and
            proof["prepared_runtime"] == json.loads((runtime / "prepared.json").read_text()),
            "Qualified runtime source differs")
    for name, entry in proof["archives"].items():
        require(digest(runtime / "sysroot/lib" / name) == entry["sha256"],
                f"Qualified runtime archive differs: {name}")
    for name, sha in proof["openorbis_inputs"].items():
        require(digest(inputs / name) == sha, f"SDK link input differs: {name}")
    # Reuse only the public SDK interface from the hash-locked archive.
    video = output / "libSceVideoOut.so"
    found = False
    with tarfile.open(archive, "r|gz") as source:
        for member in source:
            if member.name != link.PREFIX + "lib/" + video.name:
                continue
            require(member.isfile() and not found, "Invalid VideoOut interface")
            with video.open("xb") as stream:
                stream.write(source.extractfile(member).read())
            found = True
    require(found, "Missing VideoOut interface")
    return video


def test_host(runtime, output):
    # The locked Orbis declarations are used after the host's system headers.
    # GCC is explicit: the installed Clang 22 lacks its host sanitizer runtime.
    common = ["-g", "-O1", "-Wall", "-Wextra", "-Werror", "-fsanitize=address,undefined",
              "-fno-sanitize-recover=all"]
    core = output / "presenter-host.o"
    exe = output / "test-videoout"
    run("gcc", "-std=c11", "-Wpedantic", *common, "-c", str(HERE / "presenter.c"), "-o", str(core))
    run("g++", "-std=c++20", *common, "-idirafter", str(runtime / "base/include"),
        str(HERE / "videoout.cpp"), str(HERE / "test_videoout.cpp"), str(core), "-o", str(exe))
    results = {}
    env = dict(os.environ, ASAN_OPTIONS="halt_on_error=1:detect_leaks=1",
               UBSAN_OPTIONS="halt_on_error=1")
    for test in SCENARIOS:
        result = subprocess.run([str(exe), test], cwd=KIT, env=env, text=True,
                                capture_output=True, timeout=15, check=True)
        require(result.stdout.strip() == f"PASS {test}" and not result.stderr,
                f"Unexpected host result: {test}")
        results[test] = "PASS"
    return {"compiler": run("gcc", "--version").splitlines()[0],
            "sanitizers": ["address", "undefined"], "scenarios": results,
            "execution": "HOST_SIMULATED_VIDEOOUT"}


def test_target(runtime, inputs, video, output):
    base = runtime / "base"
    flags = ["--target=x86_64-pc-freebsd12-elf", "-D_GNU_SOURCE", "-D__PS4__",
             "-D__ORBIS__", "-D__OPENORBIS__", "-fPIC", "-funwind-tables",
             "-march=btver2", "-fshort-wchar", "--sysroot=" + str(base),
             "-isystem", str(runtime / "sysroot/libc-overlay"), "-isystem", str(base / "include"),
             f"-ffile-prefix-map={KIT}=/ps4-kit",
             f"-ffile-prefix-map={runtime}=/ps4-kit-orbis-runtime",
             f"-ffile-prefix-map={output}=/qualification",
             "-O2", "-Wall", "-Wextra", "-Werror"]
    core, adapter, combined = (output / name for name in
                               ("presenter-orbis.o", "videoout-orbis.o", "presenter-combined.o"))
    run(f"clang-{link.runtime.LLVM_MAJOR}", *flags, "-std=c11", "-Wpedantic",
        "-c", str(HERE / "presenter.c"), "-o", str(core))
    run(f"clang++-{link.runtime.LLVM_MAJOR}", "-nostdinc++", "-isystem", str(runtime / "sysroot/include/c++/v1"),
        *flags, "-std=c++20", "-c", str(HERE / "videoout.cpp"), "-o", str(adapter))
    run(f"ld.lld-{link.runtime.LLVM_MAJOR}", "-r", "-o", str(combined), str(core), str(adapter))
    objects = {}
    for path in (core, adapter, combined):
        require(link.runtime.read_elf(path) == 1, "Expected one target object")
        objects[path.name] = digest(path)

    # A link fixture, not a graphics demo or proof of execution. Both object
    # files are directly included (no section garbage collection).
    fixture = output / "link-fixture.c"
    fixture.write_text("int main(void) { return 0; }\n")
    obj = output / "link-fixture.o"
    run(f"clang-{link.runtime.LLVM_MAJOR}", *flags, "-std=c11", "-c", str(fixture), "-o", str(obj))
    elf = output / "presenter-link.elf"
    run(f"ld.lld-{link.runtime.LLVM_MAJOR}", "-m", "elf_x86_64", "-pie", "--no-undefined",
        "--script", str(inputs / "link.x"), "--eh-frame-hdr", "-L" + str(inputs / "lib"),
        "-L" + str(video.parent), "-o", str(elf), str(inputs / "lib/crt1.o"), str(obj),
        str(combined), "--start-group",
        *[str(inputs / "lib" / n) for n in link.C_ARCHIVES],
        "-lkernel", "-lSceLibcInternal", "-lSceSystemService", "-lSceVideoOut", "--end-group")
    header = run(f"llvm-readelf-{link.runtime.LLVM_MAJOR}", "-h", str(elf))
    require(all(x in header for x in ("ELF64", "DYN (Shared object file)", "X86-64")),
            "Invalid target ELF")
    dynamic = run(f"llvm-readelf-{link.runtime.LLVM_MAJOR}", "-d", str(elf))
    needed = re.findall(r"Shared library: \[([^\]]+)\]", dynamic)
    require(set(needed) == set(INTERFACES) and len(needed) == len(INTERFACES)
            and "PIE" in dynamic and not re.search(r"\((RPATH|RUNPATH)\)", dynamic),
            "Unexpected target dependencies")
    imports = link.symbols(run(f"llvm-nm-{link.runtime.LLVM_MAJOR}", "--dynamic", "--undefined-only",
                               "--format=posix", str(elf)))
    providers = {name: link.symbols(run(f"llvm-nm-{link.runtime.LLVM_MAJOR}", "--dynamic", "--defined-only",
                                       "--extern-only", "--format=posix",
                                       str(video if name == video.name else inputs / "lib" / name)))
                 for name in INTERFACES}
    matches = link.import_map(imports, providers)
    require(all(matches.values()), "Unattributed dynamic imports")
    require(not any("sceKernelJit" in name for name in imports), "Unexpected JIT import")
    exported = link.symbols(run(f"llvm-nm-{link.runtime.LLVM_MAJOR}", "--defined-only", "--extern-only",
                                "--format=posix", str(elf)))
    names = ["kp_videoout_" + name for name in ("start", "poll", "wait", "present", "stop", "error")]
    require(all(exported.get(name) == "T" for name in names), "Presenter implementation not linked")
    return {"compiler": run(f"clang-{link.runtime.LLVM_MAJOR}", "--version").splitlines()[0],
            "objects_sha256": objects, "videoout_interface_sha256": digest(video),
            "elf": {"sha256": digest(elf), "bytes": elf.stat().st_size,
                    "needed": needed, "imports": matches, "presenter_exports": names},
            "execution": "ELF_LINKED_NOT_EXECUTED"}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("runtime", "c-inputs", "openorbis-archive", "output"):
        parser.add_argument("--" + name, type=Path, required=True)
    args = parser.parse_args()
    runtime, inputs, archive, output = (getattr(args, name).resolve() for name in
                                       ("runtime", "c_inputs", "openorbis_archive", "output"))
    try:
        require(not run("git", "status", "--porcelain", "--", str(HERE)).strip(),
                "Commit presenter sources before qualifying them")
        output.mkdir(exist_ok=False)
        video = verify_inputs(runtime, inputs, archive, output)
        result = {"schema_version": 1, "kit_commit": run("git", "rev-parse", "HEAD").strip(),
                  "sources_sha256": {name: digest(HERE / name) for name in SOURCES},
                  "openorbis_archive_sha256": digest(archive),
                  "host": test_host(runtime, output),
                  "target": test_target(runtime, inputs, video, output),
                  "hardware_execution": "NOT_PERFORMED",
                  "mesa_egl_integration": "NOT_PERFORMED"}
        (output / "evidence.json").write_text(json.dumps(result, indent=2) + "\n")
        print(f"Host scenarios: {len(result['host']['scenarios'])}; "
              f"ELF imports: {len(result['target']['elf']['imports'])}; "
              f"ELF SHA-256: {result['target']['elf']['sha256']}")
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        parser.exit(1, f"VideoOut qualification failed: {error}\n")


if __name__ == "__main__":
    main()
