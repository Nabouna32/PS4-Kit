#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Build/link the locked offscreen graphics candidate. Never execute target ELF."""
import argparse
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import subprocess
import tarfile
import tempfile

KIT = Path(__file__).resolve().parents[1]
LOCK = json.loads((KIT / "gpu/kodi-mesa.lock.json").read_text())
spec = importlib.util.spec_from_file_location("c_link", KIT / "toolchain/qualify-kodi-link.py")
link = importlib.util.module_from_spec(spec)
spec.loader.exec_module(link)
digest = link.runtime.digest
run = link.runtime.run


def require(condition, message):
    if not condition:
        raise ValueError(message)


def verify_inputs(work, runtime, c_inputs, archive, kodi):
    mesa = work / "mesa-stable"
    locked = LOCK["mesa"]
    require(not run("git", "-C", str(mesa), "status", "--porcelain").strip(),
            "Mesa source is modified")
    require(run("git", "-C", str(mesa), "rev-parse", "HEAD^{tree}").strip()
            == locked["patched_tree"], "Mesa tree differs from lock")
    # Replay every patch against the pinned base in a private index.
    with tempfile.TemporaryDirectory() as temp:
        env = dict(os.environ, GIT_INDEX_FILE=str(Path(temp) / "index"))
        git = ["git", "-C", str(mesa)]
        subprocess.run(git + ["read-tree", locked["base_commit"]], env=env, check=True)
        for name, sha in locked["patch_sha256"].items():
            patch = KIT / name
            require(digest(patch) == sha, f"Patch digest differs: {name}")
            subprocess.run(git + ["apply", "--cached", "--whitespace=error", str(patch)],
                           env=env, check=True)
        tree = subprocess.check_output(git + ["write-tree"], env=env, text=True).strip()
        require(tree == locked["patched_tree"], "Patch replay produced a different tree")
    run("python3", "-B", str(KIT / "toolchain/prepare-kodi-runtime.py"),
        "verify", "--output", str(runtime))
    proof = json.loads((KIT / LOCK["runtime"]["evidence"]).read_text())["qualification"]
    for name, entry in proof["runtime"]["archives"].items():
        require(digest(runtime / "sysroot/lib" / name) == entry["sha256"],
                f"Runtime archive differs: {name}")
    for name, sha in proof["openorbis_inputs"].items():
        require(digest(c_inputs / name) == sha, f"C input differs: {name}")
    require(digest(archive) == LOCK["runtime"]["openorbis_sha256"], "OpenOrbis digest differs")
    for name, sha in LOCK["zlib"]["outputs_sha256"].items():
        require(digest(work / "target-zlib" / name) == sha, f"zlib output differs: {name}")
    for name, entry in LOCK["host_packages"].items():
        package = work / "host-inputs" / entry["filename"]
        require(digest(package) == entry["sha256"], f"Host package differs: {name}")
        # Verify the extracted inputs that are actually consumed.
        relative = "usr/include" if name == "drm" else "usr/lib/python3/dist-packages"
        with tempfile.TemporaryDirectory() as temp:
            run("dpkg-deb", "-x", str(package), temp)
            require(link.prepare.tree_digest(Path(temp) / relative) ==
                    link.prepare.tree_digest(work / "host-inputs" / name / relative),
                    f"Extracted host inputs differ: {name}")
    for key, command in (("clang", ["clang-22", "--version"]),
                         ("meson", ["meson", "--version"]),
                         ("ninja", ["ninja", "--version"]),
                         ("glslang", ["glslangValidator", "--version"]),
                         ("cmake", ["cmake", "--version"]),
                         ("python", ["python3", "--version"])):
        require(run(*command).splitlines()[0] == LOCK["tools"][key],
                f"Tool version differs: {key}")
    require(not run("git", "-C", str(kodi), "status", "--porcelain", "--",
                    "probes/graphics", "probes/common").strip(), "Kodi probe inputs modified")
    require(not run("git", "status", "--porcelain", "--", "runtime", "gpu/mesa-overlay").strip(),
            "Kit build inputs modified")


def write_exact(path, contents):
    if path.exists():
        require(path.read_text() == contents, f"Existing build input differs: {path.name}")
    else:
        path.write_text(contents)


def build(work, runtime, c_inputs, jobs):
    cross = (KIT / "gpu/kodi-mesa.cross.ini.in").read_text()
    for key, path in (("WORKSPACE", work), ("RUNTIME", runtime),
                      ("KIT", KIT), ("C_INPUTS", c_inputs)):
        require(not any(c in str(path) for c in ("'", "\\", "\n")), "Unsupported path")
        cross = cross.replace("@" + key + "@", str(path))
    write_exact(work / "cross.ini", cross)
    pc = work / "target-pkgconfig"
    pc.mkdir(exist_ok=True)
    drm = work / "host-inputs/drm/usr/include"
    zlib = work / "target-zlib"
    write_exact(pc / "libdrm_amdgpu.pc",
                f"Name: libdrm_amdgpu\nDescription: Header declarations only; PS4 Kit implements the interface\n"
                f"Version: 2.4.134\nCflags: -I{drm} -I{drm}/libdrm\nLibs:\n")
    write_exact(pc / "zlib.pc",
                f"prefix={zlib}\nName: zlib\nDescription: zlib rebuilt for Orbis\n"
                f"Version: 1.3\nLibs: -L{zlib}/lib -lz\nCflags: -I{zlib}/include\n")
    env = os.environ.copy()
    for key in ("CFLAGS", "CPPFLAGS", "CXXFLAGS", "LDFLAGS", "CPATH", "C_INCLUDE_PATH",
                "CPLUS_INCLUDE_PATH", "LIBRARY_PATH", "PKG_CONFIG_PATH", "PKG_CONFIG_LIBDIR",
                "PKG_CONFIG_SYSROOT_DIR", "CC", "CXX", "AR"):
        env.pop(key, None)
    env.update(PYTHONDONTWRITEBYTECODE="1",
               PYTHONPATH=str(work / "host-inputs/mako/usr/lib/python3/dist-packages"),
               MESA_GIT_SHA1_OVERRIDE=LOCK["mesa"]["reference_commit"])
    dest = work / "build-mesa"
    setup = ["meson", "setup", str(dest), str(work / "mesa-stable"),
             "--cross-file", str(work / "cross.ini"), "--wrap-mode=nodownload",
             *LOCK["options"]]
    if (dest / "build.ninja").exists():
        setup.append("--reconfigure")
    subprocess.run(setup, env=env, check=True)
    subprocess.run(["ninja", "-C", str(dest), "-j", str(jobs), *LOCK["targets"]],
                   env=env, check=True)


def archive_identity(path, build_root):
    with path.open("rb") as stream:
        magic = stream.read(8)
    require(magic in (b"!<arch>\n", b"!<thin>\n"), f"Not an archive: {path.name}")
    members = run("llvm-ar-22", "t", str(path)).splitlines()
    headers = run("llvm-readelf-22", "-h", str(path))
    require(len(members) > 0 and headers.count("REL (Relocatable file)") == len(members)
            and headers.count("ELF64") == len(members)
            and headers.count("FreeBSD") == len(members), f"Invalid target objects: {path.name}")
    result = {"sha256": digest(path), "bytes": path.stat().st_size,
              "orbis_objects": len(members), "thin": magic == b"!<thin>\n"}
    if result["thin"]:
        identities = []
        for member in members:
            obj = (path.parent / member).resolve()
            require(obj.is_relative_to(build_root), "Thin archive member outside build tree")
            identities.append([str(obj.relative_to(build_root)), digest(obj)])
        result["members_sha256"] = hashlib.sha256(
            json.dumps(identities, separators=(",", ":")).encode()).hexdigest()
    return result


def qualify(work, runtime, c_inputs, archive, kodi, output):
    output.mkdir(exist_ok=False)
    mesa = work / "mesa-stable"
    build_root = work / "build-mesa"
    base = runtime / "base"
    sysroot = runtime / "sysroot"
    libs = [sysroot / "lib" / n for n in link.runtime.LIBRARIES]
    archives = {name: archive_identity(build_root / name, build_root) for name in LOCK["targets"]}
    interfaces = output / "interfaces"
    interfaces.mkdir()
    extra = ("libSceGnmDriver.so", "libSceVideoOut.so")
    extra_hashes = {}
    with tarfile.open(archive, "r|gz") as source:
        for member in source:
            for name in extra:
                if member.name != link.PREFIX + "lib/" + name:
                    continue
                require(member.isfile() and name not in extra_hashes, "Invalid extra interface")
                target = interfaces / name
                with target.open("xb") as stream:
                    stream.write(source.extractfile(member).read())
                extra_hashes[name] = digest(target)
    require(set(extra_hashes) == set(extra), "Missing graphics interface")
    kodi_commit = run("git", "-C", str(kodi), "rev-parse", "HEAD").strip()
    build_id = hashlib.sha256((LOCK["mesa"]["patched_tree"] + kodi_commit).encode()).hexdigest()
    flags = ["--target=x86_64-pc-freebsd12-elf", "-D_GNU_SOURCE", "-D__PS4__",
             "-D__ORBIS__", "-D__OPENORBIS__", "-fPIC", "-funwind-tables", "-march=btver2",
             "-fshort-wchar", "--sysroot=" + str(base), "-isystem", str(sysroot / "libc-overlay"),
             "-isystem", str(base / "include"), f"-ffile-prefix-map={work}=/ps4-kit-mesa",
             f"-ffile-prefix-map={runtime}=/ps4-kit-kodi-runtime",
             f"-ffile-prefix-map={KIT}=/ps4-kit", f"-ffile-prefix-map={kodi}=/kodi-ps4"]
    def compile_source(source, name, extra_flags, standard="c11"):
        cpp = source.suffix == ".cpp"
        cpp_flags = ["-nostdinc++", "-isystem", str(sysroot / "include/c++/v1")] if cpp else []
        run("clang++-22" if cpp else "clang-22", *cpp_flags, *flags, "-std=" + standard,
            *extra_flags, "-c", str(source), "-o", str(output / name))
        link.runtime.read_elf(output / name)

    compile_source(kodi / "probes/graphics/main.c", "probe.o",
                   ["-I" + str(mesa / "include"), "-D_POSIX_C_SOURCE=200809L",
                    f'-DPROBE_BUILD_ID="{build_id}"', "-Wall", "-Wextra", "-Wpedantic", "-Werror"])
    compile_source(KIT / "runtime/ps4_runtime.cpp", "core.o",
                   ["-O2", "-DPS4_KIT_STANDARD_EXEC_MMAP=1"], "c++20")
    compile_source(KIT / "runtime/ps4_thread_dtors.c", "registry.o", ["-O2"])
    compile_source(KIT / "runtime/ps4_dlmalloc.c", "heap.o", ["-O2"], "gnu11")
    definitions = link.symbols(run("llvm-nm-22", "--defined-only", "--extern-only",
                                   "--format=posix", str(output / "core.o")))
    wraps = sorted(n.removeprefix("__wrap_") for n in definitions if n.startswith("__wrap_"))
    target = output / "graphics.elf"
    paths = [str(build_root / name) for name in LOCK["targets"]]
    command = ["ld.lld-22", "-m", "elf_x86_64", "-pie", "--no-undefined",
               "--script", str(c_inputs / "link.x"), "--eh-frame-hdr", "-L" + str(c_inputs / "lib"),
               "-L" + str(interfaces), *[f"--wrap={fn}" for fn in wraps], "-o", str(target),
               str(c_inputs / "lib/crt1.o"), *[str(output / n) for n in
                 ("probe.o", "core.o", "registry.o", "heap.o")], "--start-group",
               *paths[:3], "--whole-archive", paths[3], "--no-whole-archive", *paths[4:],
               str(work / "target-zlib/lib/libz.a"), *map(str, libs), "-lc", "-lm",
               "-lpthread", "-ldl", "-lclang_rt.builtins-x86_64", "-lkernel",
               "-lSceLibcInternal", "-lSceSystemService", "-lSceGnmDriver", "-lSceVideoOut",
               "--end-group"]
    run(*command)
    header = run("llvm-readelf-22", "-h", str(target))
    require(all(x in header for x in ("ELF64", "DYN (Shared object file)", "X86-64")),
            "Invalid graphics ELF")
    dynamic = run("llvm-readelf-22", "-d", str(target))
    needed = re.findall(r"Shared library: \[([^\]]+)\]", dynamic)
    names = (*link.INTERFACES, *extra)
    require(set(needed) == set(names) and len(needed) == len(names) and "PIE" in dynamic
            and not re.search(r"\((RPATH|RUNPATH)\)", dynamic), "Unexpected dynamic dependencies")
    imports = link.symbols(run("llvm-nm-22", "--dynamic", "--undefined-only",
                               "--format=posix", str(target)))
    require(not any("sceKernelJitCreate" in n or "__cxa_thread_atexit" in n for n in imports),
            "Unexpected JIT or unresolved TLS import")
    providers = {name: link.symbols(run("llvm-nm-22", "--dynamic", "--defined-only",
                                       "--extern-only", "--format=posix",
                                       str((interfaces if name in extra else c_inputs / "lib") / name)))
                 for name in names}
    mapped = link.import_map(imports, providers)
    require(all(mapped.values()), 'Unattributed dynamic imports: ' + ', '.join(n for n, libs in mapped.items() if not libs))
    tls = [line.strip() for line in run("llvm-readelf-22", "-lW", str(target)).splitlines()
           if line.strip().startswith("TLS ")]
    require(len(tls) == 1, "Expected TLS program header")
    return {"schema_version": 1, "status": "ELF_LINKED_NOT_EXECUTED",
            "mesa_tree": LOCK["mesa"]["patched_tree"], "patches_replayed": len(LOCK["mesa"]["patch_sha256"]),
            "kit_commit": run("git", "rev-parse", "HEAD").strip(), "kodi_commit": kodi_commit,
            "lock_sha256": digest(KIT / "gpu/kodi-mesa.lock.json"), "build_id": build_id,
            "archives": archives, "extra_interfaces_sha256": extra_hashes,
            "elf": {"sha256": digest(target), "bytes": target.stat().st_size,
                    "needed": needed, "dynamic_import_count": len(imports),
                    "strong_import_count": sum(t not in ("w", "v") for t in imports.values()),
                    "import_providers": mapped, "tls_program_header": tls[0]},
            "hardware_execution": "NOT_PERFORMED", "native_presentation": "NOT_IMPLEMENTED"}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("workspace", "runtime", "c-inputs", "openorbis-archive", "kodi", "output"):
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("--jobs", type=int, default=8)
    args = parser.parse_args()
    work, runtime, c_inputs, archive, kodi, output = (
        getattr(args, name).resolve() for name in
        ("workspace", "runtime", "c_inputs", "openorbis_archive", "kodi", "output"))
    try:
        require(args.jobs > 0 and not output.exists(), "Use a fresh output directory and positive job count")
        verify_inputs(work, runtime, c_inputs, archive, kodi)
        build(work, runtime, c_inputs, args.jobs)
        result = qualify(work, runtime, c_inputs, archive, kodi, output)
        (output / "evidence.json").write_text(json.dumps(result, indent=2) + "\n")
        print(json.dumps({k: v for k, v in result["elf"].items() if k != "import_providers"}, indent=2))
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        parser.exit(1, f"Graphics qualification failed: {error}\n")
