#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Export a local SDK candidate from verified runtime and graphics inputs."""
import argparse
import runpy
import tempfile
import importlib.util
import json
import hashlib
from pathlib import Path
import shutil
import subprocess
import tarfile

HERE = Path(__file__).resolve().parent
KIT = HERE.parent
LLVM_VERSION = dict(line.split("=", 1) for line in (HERE / "orbis-runtime.lock").read_text().splitlines() if line)["LLVM_VERSION"]
LLVM_MAJOR = LLVM_VERSION.split(".")[0]
spec = importlib.util.spec_from_file_location("graphics", KIT / "gpu/qualify-mesa.py")
graphics = importlib.util.module_from_spec(spec)
spec.loader.exec_module(graphics)
digest, run, require = graphics.digest, graphics.run, graphics.require
verifier_spec = importlib.util.spec_from_file_location("verify_sdk", HERE / "verify-orbis-sdk.py")
verifier = importlib.util.module_from_spec(verifier_spec)
verifier_spec.loader.exec_module(verifier)
inventory, verify = verifier.inventory, verifier.verify
wchar_spec = importlib.util.spec_from_file_location("wchar_limits", HERE / "wchar-limits.py")
wchar_limits = importlib.util.module_from_spec(wchar_spec)
wchar_spec.loader.exec_module(wchar_limits)
REQUIRED_STUBS = ("libSceUsbStorage.so", "libSceUsbStorageAux.so", "libSceKeyboard.so", "libSceMouse.so", "libSceVideodec2.so", "libSceNet.so", "libSceNetCtl.so", "libSceAudioOut.so", "libScePad.so",
         "libSceUserService.so", "libSceSysmodule.so", "libSceGnmDriver.so", "libSceVideoOut.so")


# Classer chaque en-tête du répertoire runtime avant un export : ne pas
# oublier un nouveau contrat et ne pas livrer implicitement un détail privé.
PUBLIC_RUNTIME_HEADERS = frozenset((
    "audio.h", "audio_port.h", "avc_session.hpp", "capabilities.h", "diagnostics.h", "fd.h",
    "firmware.h", "ime.hpp", "keyboard.h", "lifecycle.h", "mdns.h", "mdns_transport.h", "memory.h",
    "mixer.h", "mouse.h", "mouse_events.h", "network_info.h", "pad.h", "pad_haptics.h", "pad_sensors.h", "pcm.h", "pcm_block.h", "pixels.h", "plane_upload.h",
    "socket.h", "system_icons.h", "videodec2.h", "volumes.h",
))
# Export distinct du fournisseur CPython, avec son propre manifeste.
PRIVATE_PROVIDER_HEADERS = frozenset(("cpython-fd-policy.h",))


def copy_runtime_headers(source, output):
    require(source.is_dir() and not source.is_symlink(), "Invalid runtime header directory")
    entries = {p.name: p for p in source.iterdir()}
    expected = PUBLIC_RUNTIME_HEADERS | PRIVATE_PROVIDER_HEADERS
    require(not PUBLIC_RUNTIME_HEADERS & PRIVATE_PROVIDER_HEADERS, "Overlapping header classes")
    require(set(entries) == expected,
            f"Unclassified/missing runtime headers: extra={sorted(set(entries)-expected)} "
            f"missing={sorted(expected-set(entries))}")
    require(all(p.is_file() and not p.is_symlink() for p in entries.values()),
            "Invalid runtime header input")
    include = output / "include"
    target = include / "ps4-kit"
    require(not output.is_symlink() and not include.is_symlink() and not target.is_symlink(),
            "Redirected public header directory")
    for name in PUBLIC_RUNTIME_HEADERS:
        dest = target / name
        require(not dest.exists() and not dest.is_symlink(), f"Duplicate export path: {dest}")
    for name in sorted(PUBLIC_RUNTIME_HEADERS):
        copy_file(entries[name], target / name)


def write_link_script(source, target):
    """Match the 32-byte TLS layout used by the Orbis packaging tools."""
    original = "\t.tls : {\n\t\t*(.tdata);\n\t\t*(.tbss);\n\t}"
    aligned = """    .tls ALIGN(32) : ALIGN(32) {
        *(.tdata .tdata.*);
        *(.tbss .tbss.*);
        . = ALIGN(32);
    }"""
    script = source.read_text()
    require(script.count(original) + script.count(aligned) == 1, "Unexpected Orbis TLS layout")
    target.write_text(script.replace(original, aligned))


def copy_file(source, dest):
    require(source.is_file() and not source.is_symlink(), f"Invalid input: {source}")
    dest.parent.mkdir(parents=True, exist_ok=True)
    require(not dest.exists(), f"Duplicate export path: {dest}")
    shutil.copyfile(source, dest)


def copy_tree(source, dest, omit=()):
    require(source.is_dir() and not source.is_symlink(), f"Invalid tree: {source}")
    for child in sorted(source.iterdir()):
        if child.name in omit:
            continue
        target = dest / child.name
        require(not child.is_symlink(), f"Unexpected symlink: {child}")
        if child.is_dir():
            copy_tree(child, target)
        else:
            copy_file(child, target)


def copy_libc_headers(runtime, output):
    """Keep declarations for SDK consumers separate from runtime proof inputs."""
    target = output / "libc-overlay"
    copy_tree(runtime / "sysroot/libc-overlay", target)
    copy_tree(HERE / "sdk-libc-overlay", target)


def adapt_orbis_header(raw, name, patch):
    # La garde optionnelle concerne uniquement le type RTC sans garde.
    require(hashlib.sha256(raw).hexdigest() == patch["sha256"],
            f"En-tête Orbis différent : {name}")
    prefix = "#pragma once\n" if patch.get("pragma_once", False) else ""
    prefix += "".join(f"#include <{item}>\n" for item in patch["includes"])
    for declaration in patch.get("remove_lines", ()):
        line = (declaration + "\n").encode("ascii")
        require(raw.splitlines(keepends=True).count(line) == 1,
                f"Déclaration Orbis inattendue : {name}: {declaration}")
        raw = b"".join(part for part in raw.splitlines(keepends=True) if part != line)
    return prefix.encode("ascii") + raw


def adapt_orbis_headers(output):
    # Préserver les déclarations et les octets de la source OpenOrbis 0.5.4.
    for name, patch in json.loads((HERE / "orbis-includes.json").read_text()).items():
        header = output / "include/orbis" / name
        header.write_bytes(adapt_orbis_header(header.read_bytes(), name, patch))


def export_ipv4_multicast(output):
    """Adapter uniquement les copies publiques des deux en-têtes verrouillés."""
    for directory in ("libc-overlay", "include"):
        path = output / directory / "netinet/in.h"
        header = path.read_text()
        # A08 (#180) confirme 9/10 et 12/13. Retirer les noms Linux
        # qui désignent des opérations différentes aux mêmes numéros.
        for old, new in (
            ("#define IP_PKTOPTIONS      9\n", ""),
            ("#define IP_PMTUDISC        10\n", ""),
            ("#define IP_MTU_DISCOVER    10\n", ""),
            ("#define IP_MULTICAST_IF    32\n", "#define IP_MULTICAST_IF    9\n"),
            ("#define IP_MULTICAST_TTL   33\n", "#define IP_MULTICAST_TTL   10\n"),
            ("#define IP_RECVTTL         12\n", ""),
            ("#define IP_RECVTOS         13\n", ""),
            ("#define IP_ADD_MEMBERSHIP  35\n", "#define IP_ADD_MEMBERSHIP  12\n"),
            ("#define IP_DROP_MEMBERSHIP 36\n", "#define IP_DROP_MEMBERSHIP 13\n"),
        ):
            require(header.count(old) == 1, f"Unexpected multicast declaration in {path}: {old}")
            header = header.replace(old, new)
        path.write_text(header)


def payload_digest(path):
    # llvm-ar p emits member payloads in archive order, including duplicates.
    sha = hashlib.sha256()
    with subprocess.Popen([f"llvm-ar-{LLVM_MAJOR}", "p", str(path)], stdout=subprocess.PIPE) as proc:
        for chunk in iter(lambda: proc.stdout.read(1024 * 1024), b""):
            sha.update(chunk)
        require(proc.wait() == 0, f"Could not read archive payload: {path}")
    return sha.hexdigest()


def export_archive(source, dest, build_root, expected):
    identity = graphics.archive_identity(source, build_root)
    require(identity == expected, f"Mesa archive changed: {source.name}")
    if not identity["thin"]:
        copy_file(source, dest)
    else:
        members = [(source.parent / name).resolve() for name in
                   run(f"llvm-ar-{LLVM_MAJOR}", "t", str(source)).splitlines()]
        require(all(p.is_relative_to(build_root) and p.is_file() for p in members),
                "Thin archive references external files")
        subprocess.run([f"llvm-ar-{LLVM_MAJOR}", "qcD", str(dest), *map(str, members)], check=True)
        run(f"llvm-ar-{LLVM_MAJOR}", "sD", str(dest))
    actual = graphics.archive_identity(dest, dest.parent)
    require(not actual["thin"] and actual["orbis_objects"] == identity["orbis_objects"],
            f"Exported archive identity differs: {dest.name}")
    actual["payload_sha256"] = payload_digest(dest)
    require(actual["payload_sha256"] == payload_digest(source),
            f"Archive payload changed: {dest.name}")
    return actual


COMPAT_ARCHIVES = {"lib/lib" + name + ".a" for name in
                   ("SDL2", "SDL2main", "SDL2_image", "crypt", "resolv", "rt", "util", "xnet")}


def compatibility_input(name):
    if name in COMPAT_ARCHIVES or name in {"include/ft2build.h", "include/stb/LICENSE"}:
        return True
    if not name.endswith(".h"):
        return False
    return (name.startswith(("include/SDL2/", "include/freetype/")) or
            (name.startswith("include/stb/") and name.count("/") == 2) or
            name == "include/stb/deprecated/rrsprintf.h")


def extract_interfaces(archive, output, evidence, expected_count=422):
    # L’empreinte de l’archive complète est vérifiée par graphics.verify_inputs.
    prefix = graphics.link.PREFIX
    libraries = prefix + "lib/"
    seen = set()
    license_seen = False
    extras = set()
    with tarfile.open(archive, "r|gz") as source:
        for member in source:
            if member.name == prefix + "LICENSE":
                require(member.isfile() and not license_seen, "Invalid OpenOrbis license")
                with (output / "licenses/OpenOrbis-LICENSE").open("xb") as stream:
                    stream.write(source.extractfile(member).read())
                license_seen = True
                continue
            relative = member.name.removeprefix(prefix)
            if member.name.startswith(prefix) and compatibility_input(relative):
                parts = relative.split("/")
                require(member.isfile() and relative not in extras and
                        not any(part in ("", ".", "..") or "\\" in part for part in parts),
                        f"Entrée OpenOrbis incorrecte : {relative}")
                target = output / relative
                target.parent.mkdir(parents=True, exist_ok=True)
                with target.open("xb") as stream:
                    shutil.copyfileobj(source.extractfile(member), stream)
                extras.add(relative)
                continue
            if not member.name.startswith(libraries) or not member.name.endswith(".so"):
                continue
            name = member.name[len(libraries):]
            require(member.isfile() and "/" not in name and "\\" not in name
                    and name not in seen, f"Invalid OpenOrbis interface: {name}")
            target = output / "lib" / name
            data = source.extractfile(member).read()
            # Les entrées du runtime déjà qualifiées doivent être identiques.
            if target.exists() or target.is_symlink():
                require(not target.is_symlink() and target.is_file() and target.read_bytes() == data,
                        f"OpenOrbis interface conflict: {name}")
            else:
                with target.open("xb") as stream:
                    stream.write(data)
            if name == "libSceKeyboard.so":
                require(digest(target) == "cd991739a40611f1e80c037b2105390e2d250f2c43114440e98346736c7f3ce8",
                        "Interface OpenOrbis Keyboard différente")
            if name == "libSceVideodec2.so":
                require(digest(target) == "ce337199daa267e6595514ed0732abd403c07f56043f6696d9ad078939c324da",
                        "Interface OpenOrbis Videodec2 différente")
            if name in evidence["extra_interfaces_sha256"]:
                require(digest(target) == evidence["extra_interfaces_sha256"][name],
                        f"Graphics interface differs: {name}")
            seen.add(name)
    require(COMPAT_ARCHIVES <= extras and "include/stb/LICENSE" in extras and
            len(extras) == 87 + 89 + 22 + 1 + len(COMPAT_ARCHIVES),
            f"Compléments OpenOrbis incomplets : {len(extras)} fichiers")
    require(license_seen, "Missing OpenOrbis license")
    require(len(seen) == expected_count and set(REQUIRED_STUBS) <= seen,
            f"Incomplete OpenOrbis interfaces: {len(seen)}/{expected_count}")


def runtime_link_wrap_policy(defined):
    wraps = sorted(n.removeprefix("__wrap_") for n in defined if n.startswith("__wrap_"))
    require("exit" in wraps, "Contrat de sortie absent du runtime applicatif")
    required_paths = {
        "open", "close", "stat", "lstat", "access", "mkdir", "rmdir", "unlink", "rename",
        "getcwd", "chdir", "fchdir", "fstatat", "openat", "faccessat", "mkdirat", "renameat",
        "unlinkat", "fchmodat", "realpath", "readlink", "readlinkat",
    }
    require(required_paths <= set(wraps),
            "Le runtime fichier commun n'est pas lié au noyau SDK")
    require("utimensat" not in wraps,
            "utimensat doit rester fourni par la libc (risque de récursion utimes)")
    return " ".join("-Wl,--wrap=" + n for n in wraps) + "\n"


def compile_runtime(output, runtime, *, installed=False):
    for mode in ("debug", "release"):
        lib = output / "lib"
        if mode == "release":
            lib = lib / mode
            lib.mkdir()
        compile_variant(output, runtime, installed, mode, lib)


def compile_variant(output, runtime, installed, mode, lib):
    base = runtime if installed else runtime / "base"
    sysroot = runtime if installed else runtime / "sysroot"
    flags = ["--target=x86_64-pc-freebsd12-elf", "-D_GNU_SOURCE",
             "-D__PS4__", "-D__ORBIS__", "-D__OPENORBIS__", "-fPIC",
             "-funwind-tables", "-march=btver2", "-fshort-wchar",
             "--sysroot=" + str(base), "-isystem", str(sysroot / "libc-overlay"),
             "-isystem", str(base / "include"), "-O2",
             f"-ffile-prefix-map={KIT}=/ps4-kit",
             f"-ffile-prefix-map={runtime}=/ps4-kit-orbis-runtime"]
    flags.append("-DPS4_KIT_" + mode.upper() + "=1")
    if mode == "release":
        run(f"clang-{LLVM_MAJOR}", *flags, "-c", str(KIT / "runtime/release-log.c"),
            "-o", str(lib / "release-log.o"))
    if installed or mode == "release":
        presenter = KIT / "gpu/orbis-presenter"
        objects = []
        for source in ("presenter.c", "videoout.cpp", "mesa_bridge.c"):
            obj = lib / (Path(source).stem + "-native.o")
            cpp = source.endswith(".cpp")
            run(f"clang++-{LLVM_MAJOR}" if cpp else f"clang-{LLVM_MAJOR}", *flags,
                "-isystem", str((runtime if installed else output) / "include"),
                "-std=c++20" if cpp else "-std=c11", "-Wall", "-Wextra", "-Werror",
                "-c", str(presenter / source), "-o", str(obj))
            objects.append(str(obj))
        run(f"llvm-ar-{LLVM_MAJOR}", "rcsD", str(lib / "libps4kit-presenter.a"), *objects)
        for obj in objects:
            Path(obj).unlink()
    units = ("ps4_net", "ps4_statvfs") if installed else ("ps4_statvfs",)
    for unit in units:
        run(f"clang++-{LLVM_MAJOR}", "-nostdinc++", "-isystem", str(sysroot / "include/c++/v1"),
            *flags, "-std=c++20", "-ffunction-sections", "-fdata-sections",
            "-c", str(KIT / "runtime" / (unit + ".cpp")),
            "-o", str(lib / (unit + ".o")))
    if not installed:
        obj = lib / "ps4_statvfs.o"
        run(f"llvm-ar-{LLVM_MAJOR}", "rcsD", str(lib / "libps4kit-volumes.a"), str(obj))
        obj.unlink()
    for source, name, standard, extra in (
        ("ps4_runtime.cpp", "kit-core.o", "c++20",
         ["-nostdinc++", "-isystem", str(sysroot / "include/c++/v1"),
          "-DPS4_KIT_STANDARD_EXEC_MMAP=1"]),
        ("ps4_thread_dtors.c", "kit-registry.o", "c11", []),
        ("ps4_dlmalloc.c", "kit-heap.o", "gnu11", []),
    ):
        obj = lib / name
        run(f"clang++-{LLVM_MAJOR}" if source.endswith(".cpp") else f"clang-{LLVM_MAJOR}",
            *extra, *flags, "-std=" + standard, "-c", str(KIT / "runtime" / source),
            "-o", str(obj))
        require(graphics.link.runtime.read_elf(obj) == 1, "Invalid runtime object")
    # Consumers link kit-core before libc's ENOSYS stubs.
    core = lib / "kit-core.o"
    with tempfile.TemporaryDirectory(dir=output) as tmp:
        random_obj = Path(tmp) / "random.o"
        fileat_obj = Path(tmp) / "fileat.o"
        combined = Path(tmp) / "core.o"
        run(f"clang-{LLVM_MAJOR}", *flags, "-std=c11", "-c", str(KIT / "runtime/ps4_random.c"),
            "-o", str(random_obj))
        run(f"clang++-{LLVM_MAJOR}", "-nostdinc++", "-isystem", str(sysroot / "include/c++/v1"),
            *flags, "-std=c++20", "-ffunction-sections", "-fdata-sections",
            "-c", str(KIT / "runtime/ps4_fileat.cpp"), "-o", str(fileat_obj))
        run(f"ld.lld-{LLVM_MAJOR}", "-r", str(core), str(random_obj), str(fileat_obj), "-o", str(combined))
        # An application can provide getrandom. Otherwise use the Orbis fallback before libc.
        run(f"llvm-objcopy-{LLVM_MAJOR}", "--weaken-symbol=getrandom", str(combined), str(core))
    defined = graphics.link.symbols(run(f"llvm-nm-{LLVM_MAJOR}", "--defined-only", "--extern-only",
                                         "--format=posix", str(core)))
    require(defined.get("getrandom") == "W" and defined.get("getentropy") == "T",
            "Incorrect Orbis entropy provider bindings")
    policy = runtime_link_wrap_policy(defined)
    path = output / "link-wraps.txt"
    if mode == "debug":
        path.write_text(policy)
    else:
        require(policy == path.read_text(), "Les modes doivent partager les mêmes wrappers")

def metadata(output, archives):
    names = [Path(name).name for name in archives]
    tokens = ["-Wl,--start-group", "-lEGL", "-lGLESv2"]
    for name in names[2:]:
        if name == "libvulkan_radeon.a":
            tokens += ["-Wl,--whole-archive", "-lvulkan_radeon", "-Wl,--no-whole-archive"]
        else:
            tokens.append("-l" + name[3:-2])
    tokens += ["-lps4kit-presenter", "-lz", "-lSceGnmDriver", "-lSceVideoOut",
               "-Wl,--end-group"]
    pc = output / "lib/pkgconfig"
    pc.mkdir()
    prefix = "prefix=@{pcfiledir}/../..\nlibdir=@{prefix}/lib\nincludedir=@{prefix}/include\n"
    prefix = prefix.replace("@{", chr(36) + "{")
    for package, version, libs, requires in (
        ("ps4kit-graphics", "26.0.8", tokens, ""),
        ("egl", "1.5", [], "ps4kit-graphics"),
        ("glesv2", "3.2", [], "ps4kit-graphics"),
        ("zlib", graphics.LOCK["zlib"]["version"], ["-lz"], ""),
    ):
        (pc / (package + ".pc")).write_text(prefix + "\nName: " + package +
            "\nDescription: PS4 Kit target library\nVersion: " + version +
            "\nRequires: " + requires + "\nLibs: -L" + chr(36) + "{libdir} " +
            " ".join(libs) + "\nCflags: -I" + chr(36) + "{includedir}\n")
    cmake_dir = output / "lib/cmake/PS4Kit"
    cmake_dir.mkdir(parents=True)
    lines = ["# Generated from the verified native Mesa archive inventory",
             'get_filename_component(_ps4kit_root "@{CMAKE_CURRENT_LIST_DIR}/../../.." REALPATH)',
             # Les fournisseurs actifs sont indépendants du SDK de base. Le
             # chemin est relatif à l'installation et le mode de l'application.
             'get_filename_component(_ps4kit_providers "@{_ps4kit_root}/.." ABSOLUTE)',
             'if(DEFINED PS4_KIT_GRAPHICS_PROVIDERS)',
             '  set(_ps4kit_providers "@{PS4_KIT_GRAPHICS_PROVIDERS}")',
             'endif()',
             'set(_ps4kit_graphics_mode "debug")',
             'if(PS4_KIT_MODE STREQUAL "release")',
             '  set(_ps4kit_graphics_mode "release")',
             'endif()',
             'set(_ps4kit_zink "@{_ps4kit_providers}/ps4-kit-zink-cache-guard/active/debug/lib/zink_screen.o")',
             'set(_ps4kit_egl "@{_ps4kit_providers}/ps4-kit-orbis-egl-compat/active/@{_ps4kit_graphics_mode}/lib/libps4-kit-egl-compat.a")',
             "if(NOT TARGET PS4Kit::Graphics)",
             "  add_library(PS4Kit::Graphics INTERFACE IMPORTED)",
             '  set_property(TARGET PS4Kit::Graphics PROPERTY INTERFACE_INCLUDE_DIRECTORIES "@{_ps4kit_root}/include")',
             '  set_property(TARGET PS4Kit::Graphics PROPERTY INTERFACE_LINK_OPTIONS',
             '    "LINKER:--wrap=sysconf" "LINKER:--wrap=vk_icdGetInstanceProcAddr")',
             '  set_property(TARGET PS4Kit::Graphics PROPERTY INTERFACE_LINK_LIBRARIES',
             '    "@{_ps4kit_zink}"']
    for token in tokens:
        if token.startswith("-lSce"):
            item = token
        elif token == "-lps4kit-presenter":
            item = "@{_ps4kit_root}/lib/@{_kit_variant}libps4kit-presenter.a"
        elif token.startswith("-l"):
            item = "@{_ps4kit_root}/lib/lib" + token[2:] + ".a"
        else:
            item = token
        lines.append('    "' + item + '"')
    lines += ['    "@{_ps4kit_egl}"', "  )", "endif()",
              "if(NOT TARGET PS4Kit::Volumes)",
              "  add_library(PS4Kit::Volumes INTERFACE IMPORTED)",
              '  set_target_properties(PS4Kit::Volumes PROPERTIES',
              '    INTERFACE_INCLUDE_DIRECTORIES "@{_ps4kit_root}/include"',
              '    INTERFACE_LINK_LIBRARIES "@{_ps4kit_root}/lib/@{_kit_variant}libps4kit-volumes.a")',
              "endif()",
              "if(NOT TARGET PS4Kit::Keyboard)",
              "  add_library(PS4Kit::Keyboard INTERFACE IMPORTED)",
              '  set_target_properties(PS4Kit::Keyboard PROPERTIES',
              '    INTERFACE_INCLUDE_DIRECTORIES "@{_ps4kit_root}/include"',
              '    INTERFACE_LINK_LIBRARIES "-lSceKeyboard;-lSceSysmodule;-lSceUserService")',
              "endif()",
              "if(NOT TARGET PS4Kit::Mouse)",
              "  add_library(PS4Kit::Mouse INTERFACE IMPORTED)",
              '  set_target_properties(PS4Kit::Mouse PROPERTIES',
              '    INTERFACE_INCLUDE_DIRECTORIES "@{_ps4kit_root}/include"',
              '    INTERFACE_LINK_LIBRARIES "-lSceMouse;-lSceSysmodule;-lSceUserService")',
              "endif()",
              "if(NOT TARGET PS4Kit::Ime)",
              "  add_library(PS4Kit::Ime INTERFACE IMPORTED)",
              '  set_target_properties(PS4Kit::Ime PROPERTIES',
              '    INTERFACE_INCLUDE_DIRECTORIES "@{_ps4kit_root}/include"',
              '    INTERFACE_COMPILE_FEATURES "cxx_std_17"',
              '    INTERFACE_LINK_LIBRARIES "-lSceImeDialog;-lSceCommonDialog;-lSceSysmodule;-lSceUserService")',
              "endif()",
              "if(NOT TARGET PS4Kit::Videodec2)",
              "  add_library(PS4Kit::Videodec2 INTERFACE IMPORTED)",
              '  set_target_properties(PS4Kit::Videodec2 PROPERTIES',
              '    INTERFACE_INCLUDE_DIRECTORIES "@{_ps4kit_root}/include"',
              '    INTERFACE_LINK_LIBRARIES "-lSceVideodec2;-lSceSysmodule")',
              "endif()", ""]
    (cmake_dir / "PS4KitConfig.cmake").write_text("\n".join(lines).replace("@{", chr(36) + "{"))


def export(work, runtime, c_inputs, archive, qualified, output, mesa_source=None):
    graphics.load_native()
    graphics.verify_inputs(work, runtime, c_inputs, archive, mesa_source)
    evidence_path = KIT / "docs/evidence/orbis-mesa-abi.json"
    evidence = json.loads(evidence_path.read_text())
    require(evidence["native_lock_sha256"] == digest(KIT / "gpu/orbis-mesa-native.lock.json")
            and evidence["mesa_tree"] == graphics.LOCK["mesa"]["patched_tree"],
            "Native proof does not match the locks")
    runtime_proof = json.loads((HERE / "orbis-clock-runtime.lock.json").read_text())
    header_lock = json.loads((HERE / "orbis-sdk-headers.lock.json").read_text())
    require(header_lock["runtime_lock_sha256"] == digest(HERE / "orbis-runtime.lock"),
            "Header lock runtime mismatch")
    abi_path = HERE / "orbis-abi.lock.json"
    require(evidence["headers_lock_sha256"] == digest(abi_path),
            "Native proof does not match the ABI")
    require(not run("git", "status", "--porcelain").strip(), "Commit SDK recipe before export")
    require(not output.exists(), "Use a fresh export path")
    output.mkdir()
    (output / "lib").mkdir()
    (output / "licenses").mkdir()
    copy_tree(runtime / "base/include", output / "include",
              omit=("c++", "EGL", "GLES", "GLES2", "GLES3", "KHR",
                    "vulkan", "vk_video", "zlib.h", "zconf.h",
                    "SDL2", "freetype", "ft2build.h", "stb"))
    copy_tree(runtime / "sysroot/include/c++", output / "include/c++")
    copy_libc_headers(runtime, output)
    wchar_limits.export_headers(output)
    export_ipv4_multicast(output)
    adapt_orbis_headers(output)
    # Usbd utilise ses types natifs amont, pas une API libusb générale.
    usb_header = runpy.run_path(str(HERE / "orbis-usbd-header.py"))
    usbd = output / "include/orbis/Usbd.h"
    usbd_types = output / "include/orbis/_types/libusb.h"
    usbd.write_bytes(usb_header["adapt"](usbd.read_bytes(), usbd_types.read_bytes()))
    # Le type de sortie JPEG est déjà défini par OpenOrbis ; seul son nom est corrigé.
    jpeg_header = runpy.run_path(str(HERE / "orbis-jpeg-header.py"))
    jpeg = output / "include/orbis/JpegEnc.h"
    jpeg_types = output / "include/orbis/_types/jpeg.h"
    jpeg.write_bytes(jpeg_header["adapt"](jpeg.read_bytes(), jpeg_types.read_bytes()))
    # Le C exige des typedef de ses balises : aucun type ou membre nouveau.
    mono_header = runpy.run_path(str(HERE / "orbis-mono-header.py"))
    mono = output / "include/orbis/libmonovm.h"
    mono.write_bytes(mono_header["adapt"](mono.read_bytes()))
    # Corriger les deux paramètres de sortie de capacité mémoire de la copie
    # exportée ; source et résultat vérifiés, aucune modification de stub.
    memory_abi = runpy.run_path(str(HERE / "orbis-memory-abi.py"))
    libkernel = output / "include/orbis/libkernel.h"
    libkernel.write_bytes(memory_abi["repair_memory_declarations"](libkernel.read_bytes()))
    # OpenOrbis 0.5.4 fournit ici des prototypes sans contrat de paramètres.
    legacy = output / "include/orbis/Videodec2.h"
    require(digest(legacy) == "d627b78353ddb07acc5736c18058aae5eb45e550ffea96946f296c8d5ce207a6",
            "En-tête Videodec2 amont différent, réviser la compatibilité")
    legacy.write_text("#pragma once\n#include <ps4-kit/videodec2.h>\n")
    # A consumer may put include/ before libc-overlay/ (e.g. -I vs -isystem).
    # Export the same verified declaration through both search paths.
    shutil.copyfile(output / "libc-overlay/bits/stat.h", output / "include/bits/stat.h")
    for name in ("EGL", "GLES2", "GLES3", "KHR", "vulkan", "vk_video"):
        copy_tree(work / "mesa-stable/include" / name, output / "include" / name)
    presenter = KIT / "gpu/orbis-presenter"
    for name in ("mesa_bridge.h", "videoout.h", "presenter.h"):
        copy_file(presenter / name, output / "include/ps4-kit/private" / name)
    # Public, header-only helpers for already mapped CPU buffers. No decoder or driver ABI.
    for name in ("nv12.h", "nv12-copy.h", "p010.h"):
        copy_file(KIT / "gpu" / name, output / "include/ps4-kit" / name)
    # The window token and extent are derived from the locked bridge, not
    # independently chosen by a consumer.
    definitions = [line for line in (presenter / "mesa_bridge.h").read_text().splitlines()
                   if line.split()[:2] in (["#define", "KP_MESA_WIDTH"],
                                           ["#define", "KP_MESA_HEIGHT"],
                                           ["#define", "KP_MESA_NATIVE_WINDOW"])]
    require(len(definitions) == 3, "Missing native window contract")
    (output / "include/ps4-kit/window.h").write_text(
        "/* SPDX-License-Identifier: MIT; generated from mesa_bridge.h */\n"
        "#ifndef PS4KIT_WINDOW_H\n#define PS4KIT_WINDOW_H\n"
        "#include <stdint.h>\n" + "\n".join(definitions) + "\n#endif\n")
    for name in ("libc++.a", "libc++abi.a", "libunwind.a"):
        copy_file(runtime / "sysroot/lib" / name, output / "lib" / name)
    for name in runtime_proof["openorbis_inputs"]:
        if name == "link.x":
            write_link_script(c_inputs / name, output / name)
        else:
            copy_file(c_inputs / name, output / name)
    native_lstat = runpy.run_path(str(HERE / "native-lstat.py"))["apply"](output, LLVM_MAJOR)
    native_semaphore = runpy.run_path(str(HERE / "native-semaphore.py"))["apply"](output, LLVM_MAJOR)
    native_clock_sleep = runpy.run_path(str(HERE / "native-clock-sleep.py"))["apply"](output, LLVM_MAJOR)
    inet = subprocess.check_output([f"llvm-ar-{LLVM_MAJOR}", "p", output / "lib/libc.a", "inet_aton.lo"])
    require(inet.startswith(b"\x7fELF"), "Membre inet_aton.lo absent de la libc")
    (output / "lib/inet_aton.o").write_bytes(inet)
    extract_interfaces(archive, output, evidence)
    for name in graphics.LOCK["zlib"]["outputs_sha256"]:
        copy_file(work / "target-zlib" / name, output / name)
    build_root = work / "build-mesa-native"
    archives = {}
    for name in graphics.LOCK["targets"]:
        archives[name] = export_archive(build_root / name, output / "lib" / Path(name).name,
                                        build_root, evidence["archives"][name])
    objects = []
    for name, sha in evidence["native_objects_sha256"].items():
        obj = qualified / name
        require(digest(obj) == sha and graphics.link.runtime.read_elf(obj) == 1,
                f"Native presenter object differs: {name}")
        objects.append(str(obj))
    run(f"llvm-ar-{LLVM_MAJOR}", "qcD", str(output / "lib" / "libps4kit-presenter.a"), *objects)
    run(f"llvm-ar-{LLVM_MAJOR}", "sD", str(output / "lib/libps4kit-presenter.a"))
    compile_runtime(output, runtime)
    copy_file(HERE / "app-mode.cmake", output / "cmake/app-mode.cmake")
    for module in ("application.cmake", "check-oelf.cmake"):
        copy_file(HERE / module, output / "cmake" / module)
    copy_tree(KIT / "gpu/include/d3d", output / "gpu/include/d3d")
    for name in ("ps4_d3d12.c", "ps4_d3d12.h", "ps4_d3dcompile.c"):
        copy_file(KIT / "gpu" / name, output / "gpu" / name)
    for name in ("ps4_vk_wsi.cpp", "ps4_vk_wsi.h", "ps4_d3d9.cpp", "ps4_d3d9.h", "ps4_d3d9_caps.h"):
        copy_file(KIT / "gpu" / name, output / "gpu" / name)
    for name in ("rhw.vert", "solid.frag", "rhw_tex.vert", "textured.frag"):
        copy_file(KIT / "gpu/d3d9-shaders" / name, output / "gpu/d3d9-shaders" / name)
    for name in ("ps4_kit.h", "ps4_kit_diag.h", "ps4_kit_io.h", "ps4_modules.cpp",
                 "ps4_crashlog.cpp", "ps4_sampler.cpp", "ps4_profile.cpp", "ps4_net.cpp",
                 "ps4_fileat.cpp", "ps4_statvfs.cpp", "ps4_stdio.cpp", "ps4_kstate.c",
                 "ps4_string.c", "ps4_bsd.c", "ps4_netfs.cpp"):
        copy_file(KIT / "runtime" / name, output / "runtime" / name)
    copy_runtime_headers(KIT / "runtime/ps4-kit", output)
    copy_file(KIT / "toolchain/orbis-sdk-toolchain.cmake", output / "cmake/ps4-kit.cmake")
    copy_file(KIT / "toolchain/orbis-sdk-pkg-config", output / "bin/ps4-kit-pkg-config")
    (output / "bin/ps4-kit-pkg-config").chmod(0o755)
    for name in ("ps4-kit-cc", "ps4-kit-c++"):
        target = output / "bin" / name
        copy_file(HERE / "orbis-sdk-cc", target)
        target.chmod(0o755)
    copy_file(HERE / "verify-orbis-sdk.py", output / "bin/verify-orbis-sdk.py")
    # Outil de contrôle hôte uniquement ; aucun module tiers dans l'export.
    copy_file(KIT / "scripts/app_runtime.py", output / "bin/ps4-kit-package-check")
    (output / "bin/ps4-kit-package-check").chmod(0o755)
    copy_file(KIT / "scripts/app-runtime.lock.json", output / "bin/app-runtime.lock.json")
    copy_file(HERE / "provider-info-main.py", output / "bin/ps4-kit-provider-info")
    (output / "bin/ps4-kit-provider-info").chmod(0o755)
    copy_file(HERE / "medialibrary_bank.py", output / "bin/ps4-kit-medialibrary-bank")
    (output / "bin/ps4-kit-medialibrary-bank").chmod(0o755)
    copy_file(KIT / "scripts/sfo_info.py", output / "bin/ps4-kit-sfo-info")
    (output / "bin/ps4-kit-sfo-info").chmod(0o755)
    copy_file(KIT / "LICENSE", output / "licenses/PS4Kit-LICENSE")
    copy_file(runtime / f"src/llvm-project-{LLVM_VERSION}.src/LICENSE.TXT",
              output / "licenses/LLVM-LICENSE")
    copy_tree(work / "mesa-stable/licenses", output / "licenses/Mesa")
    copy_file(work / "mesa-stable/docs/license.rst", output / "licenses/Mesa-license.rst")
    copy_file(work / ("zlib-" + graphics.LOCK["zlib"]["version"]) / "LICENSE", output / "licenses/zlib-LICENSE")
    (output / "llvm-version.txt").write_text(LLVM_VERSION + "\n")
    metadata(output, archives)
    record = {"schema_version": 2,
              "kit_commit": run("git", "rev-parse", "HEAD").strip(),
              "native_proof_sha256": digest(evidence_path), "mesa_tree": evidence["mesa_tree"],
              "openorbis_sha256": digest(archive),
              "runtime_lock_sha256": digest(HERE / "orbis-runtime.lock"),
              "native_lock_sha256": evidence["native_lock_sha256"],
              "headers_lock_sha256": digest(abi_path),
              "name": "PS4 Kit",
              "prepared_runtime": json.loads((runtime / "prepared.json").read_text()),
              "clock_runtime_lock_sha256": digest(HERE / "orbis-clock-runtime.lock.json"),
              "native_lstat": native_lstat,
              "native_semaphore": native_semaphore,
              "native_clock_sleep": native_clock_sleep,
              "exported_archives": archives, "files": inventory(output),
              "status": "LOCAL_CANDIDATE_NOT_DISTRIBUTED"}
    coverage_spec = importlib.util.spec_from_file_location("coverage_orbis", HERE / "inventory-openorbis.py")
    coverage = importlib.util.module_from_spec(coverage_spec)
    coverage_spec.loader.exec_module(coverage)
    coverage.check_coverage(coverage.compare(archive, record))
    record["capabilities"] = verifier.capabilities(record["files"])
    (output / "sdk-manifest.json").write_text(json.dumps(record, indent=2) + "\n")
    return verify(output)


def export_peak(args):
    peak = 500_000_000
    if args.mesa_source:
        # checkout-index temporaire puis éventuelle copie dans le workspace.
        tree = subprocess.check_output([
            "git", "-C", args.mesa_source, "ls-tree", "-rlz",
            graphics.LOCK["mesa"]["base_commit"]])
        peak += 2 * sum(int(row.split(b"\t", 1)[0].split()[-1])
                        for row in tree.split(b"\0") if row)
    return peak


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    modes = parser.add_subparsers(dest="mode", required=True)
    create = modes.add_parser("export")
    for name in ("workspace", "runtime", "c-inputs", "openorbis-archive",
                 "qualified", "output"):
        create.add_argument("--" + name, type=Path, required=True)
    create.add_argument("--mesa-source", type=Path)
    local = modes.add_parser("runtime", help="Build local runtime objects for an installed SDK")
    local.add_argument("--sdk", type=Path, required=True)
    local.add_argument("--output", type=Path, required=True)
    check = modes.add_parser("verify")
    check.add_argument("--output", type=Path, required=True)
    verifier.add_pin_options(check)
    args = parser.parse_args()
    if args.mode != "verify":
        admit = runpy.run_path(str(KIT / "scripts/disk_guard.py"))["admit_build"]
        if args.mode == "runtime":
            admit(args.output, 500_000_000)
        else:
            mesa = args.workspace / "mesa-stable"
            admit(args.output, lambda: export_peak(args), (mesa, args.mesa_source or mesa))
    try:
        if args.mode == "runtime":
            sdk = args.sdk.resolve(strict=True)
            out = args.output.resolve()
            require(not args.output.is_symlink() and not out.exists() and not out.is_relative_to(sdk),
                    "Use a fresh external output")
            verify(sdk)
            out.parent.mkdir(parents=True, exist_ok=True)
            with tempfile.TemporaryDirectory(dir=out.parent, prefix=".kit-runtime-") as tmp:
                stage = Path(tmp) / "runtime"
                (stage / "lib").mkdir(parents=True)
                write_link_script(sdk / "link.x", stage / "link.x")
                compile_runtime(stage, sdk, installed=True)
                require((stage / "link-wraps.txt").read_bytes() == (sdk / "link-wraps.txt").read_bytes(),
                        "Wrapper set changed: regenerate the complete SDK and reconfigure consumers")
                require(not out.exists() and not out.is_symlink(), "Output already exists")
                stage.rename(out)
            print("Local runtime built, SDK wrapper set unchanged")
            return
        if args.mode == "export":
            values = [getattr(args, name).resolve() for name in
                      ("workspace", "runtime", "c_inputs", "openorbis_archive",
                       "qualified", "output")]
            record = export(*values, mesa_source=args.mesa_source)
        else:
            record = verify(args.output.resolve(), **verifier.pin_options(args))
        print(f"SDK verified: {len(record['files'])} files; {len(record['exported_archives'])} Mesa archives")
    except (OSError, ValueError, KeyError, subprocess.SubprocessError) as error:
        if isinstance(error, subprocess.CalledProcessError) and error.output:
            print(error.output)
        parser.exit(1, f"SDK export/verification failed: {error}\n")


if __name__ == "__main__":
    main()
