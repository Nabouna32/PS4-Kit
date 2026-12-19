#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Compile/link actual Kodi diagnostic sources using an exported SDK; never run target ELF."""
import argparse
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import sys

HERE = Path(__file__).resolve().parent
KIT = HERE.parent
spec = importlib.util.spec_from_file_location("export_sdk", HERE / "export-kodi-sdk.py")
exporter = importlib.util.module_from_spec(spec)
spec.loader.exec_module(exporter)
link = exporter.graphics.link
run, digest, require = exporter.run, exporter.digest, exporter.require

CMAKE = r"""
cmake_minimum_required(VERSION 3.24)
project(kodi_sdk_consumer LANGUAGES C CXX)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
find_package(PS4Kit CONFIG REQUIRED)
find_package(Threads REQUIRED)
find_package(ZLIB REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(GRAPHICS REQUIRED egl glesv2)
add_executable(abi "@{KODI}/probes/abi/main.cpp" "@{KODI}/probes/abi/abi_c.c"
               "@{KODI}/probes/abi/abi_peer.cpp")
add_executable(tls "@{KODI}/probes/abi/tls_destructor.cpp")
add_executable(pbuffer "@{KODI}/probes/graphics/main.c")
add_executable(native "@{KIT}/gpu/kodi-presenter/native_probe.c")
# Exercise pkg-config metadata as a complete, ordered static link list.
add_executable(pkg_graphics "@{KODI}/probes/graphics/main.c")
target_include_directories(native PRIVATE "@{PS4_KIT_ROOT}/include/ps4-kit/private")
target_link_libraries(abi PRIVATE Threads::Threads)
target_link_libraries(tls PRIVATE Threads::Threads)
target_link_libraries(pbuffer PRIVATE PS4Kit::Graphics)
target_link_libraries(native PRIVATE PS4Kit::Graphics)
target_link_libraries(pkg_graphics PRIVATE @{GRAPHICS_STATIC_LDFLAGS})
add_executable(zlib zlib.c)
add_executable(clock clock.cpp)
target_link_libraries(zlib PRIVATE ZLIB::ZLIB)
foreach(probe IN ITEMS abi tls pbuffer native pkg_graphics zlib clock)
  target_compile_definitions(@{probe} PRIVATE EXPECT_ORBIS_ABI=1
                             _POSIX_C_SOURCE=200809L PROBE_BUILD_ID="@{BUILD_ID}")
  target_compile_options(@{probe} PRIVATE -Wall -Wextra -Wpedantic -Werror)
  target_link_options(@{probe} PRIVATE "LINKER:-Map,@{CMAKE_BINARY_DIR}/@{probe}.map")
endforeach()
file(WRITE "@{CMAKE_BINARY_DIR}/zlib-path.txt" "@{ZLIB_LIBRARIES}")
""".replace("@{", chr(36) + "{")


def check_elf(path, sdk, graphics):
    header = run("llvm-readelf-22", "-h", str(path))
    require(all(v in header for v in ("ELF64", "DYN (Shared object file)", "X86-64")),
            "Invalid target ELF")
    dynamic = run("llvm-readelf-22", "-d", str(path))
    require("PIE" in dynamic and not re.search(r"\((RPATH|RUNPATH)\)", dynamic),
            "Unexpected dynamic identity")
    needed = re.findall(r"Shared library: \[([^\]]+)\]", dynamic)
    names = (*link.INTERFACES, "libSceGnmDriver.so", "libSceVideoOut.so") if graphics else link.INTERFACES
    require(set(needed) == set(names) and len(needed) == len(names), f"Unexpected interfaces: {needed}")
    imports = link.symbols(run("llvm-nm-22", "--dynamic", "--undefined-only",
                               "--format=posix", str(path)))
    providers = {name: link.symbols(run("llvm-nm-22", "--dynamic", "--defined-only",
                                       "--extern-only", "--format=posix", str(sdk / "lib" / name)))
                 for name in names}
    mapped = link.import_map(imports, providers)
    require(all(mapped.values()), "Unattributed imports")
    require(not any("sceKernelJitCreate" in name or "__cxa_thread_atexit" in name for name in imports),
            "Unexpected JIT or unresolved TLS symbol")
    if graphics:
        defined = run("llvm-nm-22", "--defined-only", "--format=posix", str(path))
        require(all(re.search(r"^" + name + r" [Tt] ", defined, re.M)
                    for name in ("eglCreateWindowSurface", "eglSwapBuffers",
                                 "wsi_kodi_create_surface", "kp_mesa_present")),
                "Missing native EGL/presenter implementation")
    return {"sha256": digest(path), "bytes": path.stat().st_size,
            "needed": needed, "imports": len(imports), "providers": mapped}


def references_path(text, prefix):
    """Detect a complete path inside prefix, not a neighbouring name prefix."""
    root = Path(prefix).resolve()
    option_prefixes = ("-I", "-L", "-isystem", "-iquote", "--sysroot")
    for line in text.splitlines():
        try:
            tokens = shlex.split(line)
        except ValueError:
            tokens = line.split()
        for token in tokens:
            for candidate in re.split(r"[,=]", token):
                for option in option_prefixes:
                    if candidate.startswith(option):
                        candidate = candidate[len(option):]
                        break
                if not candidate or not Path(candidate).is_absolute():
                    continue
                resolved = Path(candidate).resolve(strict=False)
                if resolved == root or root in resolved.parents:
                    return True
    return False


def command(args, log, env, fail=False, error=None):
    trial = subprocess.run(args, env=env, text=True, capture_output=True, timeout=120)
    log.write_text(trial.stdout + trial.stderr)
    if fail:
        require(trial.returncode != 0 and error in log.read_text(), f"Missing rejection: {log.name}")
    else:
        require(trial.returncode == 0, f"Command failed: {log.name}\n" + log.read_text()[-5000:])


def qualify_stat72(sdk, provider, output, env):
    """Run the three complementary checks against the same relocated export."""
    provider_sha = digest(provider)
    for check, arguments in (
        ("kodi-stat72", [sdk]),
        ("orbis-unwind", [sdk / "lib/libunwind.a"]),
        ("kodi-entropy", ["--sdk", sdk, "--provider", provider]),
    ):
        command([sys.executable, "-B", HERE / f"test-{check}.py", *arguments],
                output / f"{check}.log", env)
    require(digest(provider) == provider_sha, "Kodi provider changed during qualification")
    return {"stat72_headers": "C_CXX_BOTH_ORDERS_PASS", "unwind": "HOST_EXCEPTION_PASS",
            "entropy": "STANDALONE_WEAK_KODI_STRONG", "provider_sha256": provider_sha}


def qualify(sdk, kodi, output, provider=None):
    record = exporter.verify(sdk)
    if provider is not None:
        require(record.get("stat_abi") == "orbis-stat72", "Expected a stat72 SDK")
        require(provider.is_file(), "Missing Kodi random provider")
    require(not run("git", "-C", str(kodi), "status", "--porcelain", "--",
                    "probes/abi", "probes/graphics", "probes/common").strip(), "Kodi probe sources changed")
    output.mkdir(exist_ok=False)
    # Relocation is intentional: no link from this prefix to any Mesa build tree.
    relocated = output / "relocated-sdk"
    shutil.copytree(sdk, relocated)
    require(exporter.verify(relocated) == record, "Relocated SDK identity differs")
    source = output / "source"
    source.mkdir()
    (source / "CMakeLists.txt").write_text(CMAKE)
    (source / "zlib.c").write_text(
        '#include <zlib.h>\nint main(void) { return zlibVersion()[0] != \'1\'; }\n')
    (source / "clock.cpp").write_text(
        """#include <chrono>
#include <filesystem>
#include <system_error>
int main(int argc, char **argv) {
  auto wall = std::chrono::system_clock::now().time_since_epoch().count();
  auto mono = std::chrono::steady_clock::now().time_since_epoch().count();
  std::error_code ec;
  auto stamp = std::filesystem::last_write_time(argc > 1 ? argv[1] : ".", ec);
  return wall == 0 || mono == 0 || (!ec && stamp.time_since_epoch().count() == 0);
}
""")
    env = dict(os.environ)
    for name in ("CFLAGS", "CXXFLAGS", "CPPFLAGS", "LDFLAGS", "CPATH", "C_INCLUDE_PATH",
                 "CPLUS_INCLUDE_PATH", "LIBRARY_PATH", "CMAKE_PREFIX_PATH", "CC", "CXX"):
        env.pop(name, None)
    # A hostile host .pc path must not enter the target lookup.
    poison = output / "host-pc"
    poison.mkdir()
    (poison / "host-only.pc").write_text(
        "Name: host-only\nDescription: poison fixture\nVersion: 1\nLibs: -lhost_only\n")
    env["PKG_CONFIG_PATH"] = str(poison)
    wrapper = relocated / "bin/ps4-kit-pkg-config"
    require(subprocess.run([str(wrapper), "--exists", "host-only"], env=env).returncode != 0,
            "Host pkg-config package leaked")
    manifest = digest(relocated / "sdk-manifest.json")
    config = ["cmake", "-G", "Ninja", "-S", str(source),
              "-DCMAKE_TOOLCHAIN_FILE=" + str(relocated / "cmake/ps4-kit.cmake"),
              "-DPS4_KIT_EXPECTED_MANIFEST_SHA256=" + manifest, "-DCMAKE_BUILD_TYPE=Release",
              "-DCMAKE_C_FLAGS=-O1", "-DCMAKE_CXX_FLAGS=-O1",
              "-DCMAKE_EXE_LINKER_FLAGS=-Wl,--build-id=sha1",
              "-DKODI=" + str(kodi), "-DKIT=" + str(KIT), "-DBUILD_ID=" + manifest]
    build = output / "build"
    command([*config, "-B", str(build)], output / "configure.log", env)
    command(["cmake", "--build", str(build), "--verbose"], output / "build.log", env)
    require((build / "zlib-path.txt").read_text() == str(relocated / "lib/libz.a"),
            "CMake selected another zlib")
    results = {name: check_elf(build / name, relocated, name in ("pbuffer", "native", "pkg_graphics"))
               for name in ("abi", "tls", "pbuffer", "native", "pkg_graphics", "zlib", "clock")}
    require(not references_path((output / "build.log").read_text(), sdk),
            "Original SDK prefix leaked as a complete path component")
    # An explicit invalid ABI, wrong identity, and altered content must fail.
    command([*config, "-B", str(output / "bad-abi"), "-DCMAKE_CXX_FLAGS=-fno-short-wchar"],
            output / "bad-abi.log", env, True, "requires 16-bit wchar_t")
    command([*config, "-B", str(output / "bad-id"), "-DPS4_KIT_EXPECTED_MANIFEST_SHA256=" + "0"*64],
            output / "bad-id.log", env, True, "manifest does not match")
    command([*config, "-B", str(output / "bad-pkg"), "-DPKG_CONFIG_EXECUTABLE=/usr/bin/pkg-config"],
            output / "bad-pkg.log", env, True, "requires its isolated pkg-config wrapper")
    header = relocated / "include/ps4-kit/kodi-window.h"
    original = header.read_bytes()
    try:
        header.write_bytes(original + b"\n/* changed */\n")
        command([*config, "-B", str(output / "bad-content")],
                output / "bad-content.log", env, True, "integrity check failed")
    finally:
        header.write_bytes(original)
    extra = {}
    if provider is not None:
        extra["stat72_checks"] = qualify_stat72(relocated, provider, output, env)
    require(exporter.verify(relocated) == record, "SDK changed during qualification")
    return {**extra, "schema_version": 1, "sdk_manifest_sha256": manifest, "sdk_commit": record["kit_commit"],
            "kit_test_commit": run("git", "rev-parse", "HEAD").strip(),
            "kodi_commit": run("git", "-C", str(kodi), "rev-parse", "HEAD").strip(),
            "elf": results, "host_pkg_config_isolation": "PASS", "relocation": "PASS",
            "canonical_zlib": "PASS", "negative_tests": ["wchar", "manifest", "content", "host_pkg_config"],
            "execution": "ELF_LINKED_NOT_EXECUTED", "hardware_execution": "NOT_PERFORMED"}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("sdk", "kodi", "output"):
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("--stat72-provider", type=Path,
                        help="Also test stat72, unwind and linkage with Kodi OrbisRandom.cpp")
    args = parser.parse_args()
    try:
        provider = args.stat72_provider.resolve(strict=True) if args.stat72_provider else None
        result = qualify(args.sdk.resolve(), args.kodi.resolve(), args.output.resolve(), provider)
        (args.output / "evidence.json").write_text(json.dumps(result, indent=2) + "\n")
        if provider:
            print("stat72 headers, host unwind and standalone/Kodi entropy linkage passed")
        print("Seven CMake consumers linked; SDK relocation, zlib, isolation and four rejection tests passed")
    except (OSError, ValueError, KeyError, subprocess.SubprocessError) as error:
        parser.exit(1, f"SDK consumption failed: {error}\n")
