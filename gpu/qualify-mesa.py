#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Build/link locked offscreen or native graphics profiles; never execute target ELF."""
import argparse
import ast
import configparser
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tarfile
import tempfile

KIT = Path(__file__).resolve().parents[1]
LOCK_PATH = KIT / "gpu/orbis-mesa.lock.json"
LOCK = json.loads(LOCK_PATH.read_text())
NATIVE = None
spec = importlib.util.spec_from_file_location("c_link", KIT / "toolchain/link_tools.py")
link = importlib.util.module_from_spec(spec)
spec.loader.exec_module(link)
digest = link.runtime.digest
run = link.runtime.run


def require(condition, message):
    if not condition:
        raise ValueError(message)


def load_native():
    global NATIVE
    path = KIT / "gpu/orbis-mesa-native.lock.json"
    NATIVE = json.loads(path.read_text())
    require(NATIVE["offscreen_lock_sha256"] == digest(LOCK_PATH), "Offscreen lock mismatch")
    require(NATIVE["base_tree"] == LOCK["mesa"]["patched_tree"], "Native base mismatch")
    require(not set(NATIVE["patch_sha256"]) & set(LOCK["mesa"]["patch_sha256"]),
            "Native patch overlaps base")
    for name, sha in NATIVE["presenter_sha256"].items():
        require(digest(KIT / name) == sha, f"Native input differs: {name}")
    LOCK["mesa"]["patch_sha256"].update(NATIVE["patch_sha256"])
    LOCK["mesa"]["patched_tree"] = NATIVE["patched_tree"]
    LOCK["mesa"]["reference_commit"] = NATIVE["reference_commit"]
    LOCK["options"] = [option for option in LOCK["options"]
                       if not option.startswith("-Dradv-build-id=")]
    LOCK["options"] += ["-Dps4-orbis-videoout=true", "-Dradv-build-id=" + NATIVE["radv_build_id"]]


def build_directory(work):
    return work / ("build-mesa-native" if NATIVE else "build-mesa")


def verify_inputs(work, runtime, c_inputs, archive, mesa_source=None):
    mesa = work / "mesa-stable"
    locked = LOCK["mesa"]
    require((runtime / "sysroot/libc-overlay/bits/stat.h").is_file(),
            "PS4 Kit requires the stat header. Rebuild the runtime in a fresh workspace.")
    other_build = "build-mesa" if NATIVE else "build-mesa-native"
    require(not (work / other_build).exists(), "Use a fresh graphics workspace for this route")
    if mesa_source is not None:
        require(not mesa.is_symlink(), "Generated Mesa workspace must not be a symlink")
    else:
        require(not run("git", "-C", str(mesa), "status", "--porcelain").strip(),
                "Mesa source is modified")
        require(run("git", "-C", str(mesa), "rev-parse", "HEAD^{tree}").strip()
                == locked["patched_tree"], "Mesa tree differs from lock")
    # Replay every patch against the pinned base in a private index.
    with tempfile.TemporaryDirectory() as temp:
        env = dict(os.environ, GIT_INDEX_FILE=str(Path(temp) / "index"))
        git = ["git", "-C", str(mesa_source or mesa)]
        subprocess.run(git + ["read-tree", locked["base_commit"]], env=env, check=True)
        for name, sha in locked["patch_sha256"].items():
            patch = KIT / name
            require(digest(patch) == sha, f"Patch digest differs: {name}")
            subprocess.run(git + ["apply", "--cached", "--whitespace=error", str(patch)],
                           env=env, check=True)
        tree = subprocess.check_output(git + ["write-tree"], env=env, text=True).strip()
        require(tree == locked["patched_tree"], "Patch replay produced a different tree")
        if mesa_source is not None:
            # One generated source tree from the private index, also with a
            # bare reference repository. Do not copy it through a second tree.
            generated = git + ["--work-tree=" + str(mesa)]
            if not mesa.exists():
                mesa.mkdir()
                subprocess.run(generated + ["checkout-index", "--all", "--prefix=" + str(mesa) + "/"],
                               env=env, check=True)
            require(subprocess.run(generated + ["diff", "--no-ext-diff", "--quiet", "--"],
                                   env=env).returncode == 0,
                    "Generated Mesa tracked sources changed")
            require(not subprocess.check_output(generated + ["ls-files", "--others", "-z"],
                                                env=env),
                    "Generated Mesa contains extra files")

    run("python3", "-B", str(KIT / "toolchain/prepare-runtime.py"),
        "verify", "--output", str(runtime))
    proof = json.loads((KIT / LOCK["runtime"]["evidence"]).read_text())
    require(proof["schema_version"] == 3 and proof["llvm_version"] == LOCK["runtime"]["llvm"],
            "Runtime qualification version differs")
    qualification = proof["qualification"]
    require(qualification["link_probe_status"] == "PASSED" and
            qualification["unwind_host_status"] == "PASSED" and
            qualification["autolink"] == "PTHREAD_ONLY_NO_RT",
            "Runtime candidate qualification incomplete")
    require(proof["prepared_runtime"] == json.loads((runtime / "prepared.json").read_text()),
            "Qualified runtime source differs")
    require(proof["build_recipe_sha256"] == digest(KIT / "toolchain/build-orbis-runtime.sh"),
            "Qualified runtime build recipe differs")
    abi = json.loads((KIT / "toolchain/orbis-abi.lock.json").read_text())
    headers = json.loads((KIT / "toolchain/orbis-sdk-headers.lock.json").read_text())
    require(headers["schema_version"] == 2 and
            headers["runtime_lock_sha256"] == digest(KIT / "toolchain/orbis-runtime.lock"),
            "Runtime header lock differs")
    require(abi["headers"] == headers["runtime_header_trees_sha256"] == proof["header_trees_sha256"],
            "Runtime header identities differ")
    require(abi["prepare_sha256"] == digest(KIT / "toolchain/prepare-sysroot.sh"),
            "Unqualified sysroot recipe")
    for name, sha in abi["headers"].items():
        require(link.prepare.tree_digest(runtime / "sysroot" / name) == sha,
                f"Unexpected ABI headers: {name}")
    archives = abi["archives"]
    require(set(archives) == set(proof["archives"]), "Runtime set differs")
    for name, sha in archives.items():
        require(digest(runtime / "sysroot/lib" / name) == sha == proof["archives"][name]["sha256"],
                f"Runtime archive differs: {name}")
    for name, sha in proof["openorbis_inputs"].items():
        require(digest(c_inputs / name) == sha, f"C input differs: {name}")
    require(digest(archive) == LOCK["runtime"]["openorbis_sha256"], "OpenOrbis digest differs")
    zlib = LOCK["zlib"]
    require(digest(work / ("zlib-" + zlib["version"]) / "LICENSE") == zlib["license_sha256"],
            "zlib license differs from lock")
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
    for key, command in (("clang", [f"clang-{link.runtime.LLVM_MAJOR}", "--version"]),
                         ("lld", [f"ld.lld-{link.runtime.LLVM_MAJOR}", "--version"]),
                         ("meson", ["meson", "--version"]),
                         ("ninja", ["ninja", "--version"]),
                         ("glslang", ["glslangValidator", "--version"]),
                         ("cmake", ["cmake", "--version"]),
                         ("python", ["python3", "--version"])):
        require(run(*command).splitlines()[0] == LOCK["tools"][key],
                f"Tool version differs: {key}")
    require(not run("git", "status", "--porcelain", "--", "runtime", "gpu/mesa-overlay").strip(),
            "Kit build inputs modified")


def write_exact(path, contents):
    if path.exists():
        require(path.read_text() == contents, f"Existing build input differs: {path.name}")
    else:
        path.write_text(contents)


def build(work, runtime, c_inputs, jobs):
    cross = (KIT / "gpu/orbis-mesa.cross.ini.in").read_text()
    for key, path in (("WORKSPACE", work), ("RUNTIME", runtime),
                      ("KIT", KIT), ("C_INPUTS", c_inputs)):
        require(not any(c in str(path) for c in ("'", "\\", "\n")), "Unsupported path")
        cross = cross.replace("@" + key + "@", str(path))
    for key, name in (("CC", "clang"), ("CXX", "clang++"), ("AR", "llvm-ar"), ("STRIP", "llvm-strip"), ("LD", "ld.lld")):
        executable = shutil.which(f"{name}-{link.runtime.LLVM_MAJOR}")
        require(executable and os.path.isabs(executable), f"Missing LLVM tool: {name}")
        require(not any(c in executable for c in ("'", "\\", "\n")), "Unsupported tool path")
        cross = cross.replace("@LLVM_" + key + "@", executable)
    cross_path = work / ("cross-native.ini" if NATIVE else "cross.ini")
    if NATIVE:
        include = f"'-I{KIT}/gpu/orbis-presenter', "
        cross = cross.replace("c_args = [", "c_args = [" + include)
        cross = cross.replace("cpp_args = [", "cpp_args = [" + include)
    write_exact(cross_path, cross)
    pc = work / "target-pkgconfig"
    pc.mkdir(exist_ok=True)
    drm = work / "host-inputs/drm/usr/include"
    zlib = work / "target-zlib"
    write_exact(pc / "libdrm_amdgpu.pc",
                f"Name: libdrm_amdgpu\nDescription: Header declarations only; PS4 Kit implements the interface\n"
                f"Version: 2.4.134\nCflags: -I{drm} -I{drm}/libdrm\nLibs:\n")
    write_exact(pc / "zlib.pc",
                f"prefix={zlib}\nName: zlib\nDescription: zlib rebuilt for Orbis\n"
                f'Version: {LOCK["zlib"]["version"]}\nLibs: -L{zlib}/lib -lz\nCflags: -I{zlib}/include\n')
    env = os.environ.copy()
    for key in ("CFLAGS", "CPPFLAGS", "CXXFLAGS", "LDFLAGS", "CPATH", "C_INCLUDE_PATH",
                "CPLUS_INCLUDE_PATH", "LIBRARY_PATH", "PKG_CONFIG_PATH", "PKG_CONFIG_LIBDIR",
                "PKG_CONFIG_SYSROOT_DIR", "CC", "CXX", "AR"):
        env.pop(key, None)
    env.update(PYTHONDONTWRITEBYTECODE="1",
               PYTHONPATH=str(work / "host-inputs/mako/usr/lib/python3/dist-packages"),
               MESA_GIT_SHA1_OVERRIDE=LOCK["mesa"]["reference_commit"])
    dest = build_directory(work)
    setup = ["meson", "setup", str(dest), str(work / "mesa-stable"),
             "--cross-file", str(cross_path), "--wrap-mode=nodownload",
             *LOCK["options"]]
    # Meson conserve les options des fichiers cross dans coredata lors d'une
    # reconfiguration. Fournir explicitement les options de liaison actuelles
    # et ne purger les sondes de configuration que si elles ont changé.
    settings = configparser.ConfigParser(interpolation=None)
    settings.read_string(cross)
    expected_links = {name: ast.literal_eval(settings["built-in options"][name])
                      for name in ("c_link_args", "cpp_link_args")}
    setup.extend(f"-D{name}={value!r}" for name, value in expected_links.items())
    def selected_links():
        options = json.loads((dest / "meson-info/intro-buildoptions.json").read_text())
        return {entry["name"]: entry["value"] for entry in options if entry["name"] in expected_links}
    if (dest / "build.ninja").exists():
        setup.append("--reconfigure")
        if selected_links() != expected_links:
            setup.append("--clearcache")
    subprocess.run(setup, env=env, check=True)
    require(selected_links() == expected_links, "Meson retained outdated linker arguments")
    link_majors = set(re.findall(r"ld[.]lld-([0-9]+)", (dest / "build.ninja").read_text()))
    require(link_majors == {link.runtime.LLVM_MAJOR}, "Ninja retained outdated LLVM linker")
    subprocess.run(["ninja", "-C", str(dest), "-j", str(jobs), *LOCK["targets"]],
                   env=env, check=True)


def archive_identity(path, build_root):
    with path.open("rb") as stream:
        magic = stream.read(8)
    require(magic in (b"!<arch>\n", b"!<thin>\n"), f"Not an archive: {path.name}")
    members = run(f"llvm-ar-{link.runtime.LLVM_MAJOR}", "t", str(path)).splitlines()
    headers = run(f"llvm-readelf-{link.runtime.LLVM_MAJOR}", "-h", str(path))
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


def qualify(work, runtime, c_inputs, archive, probe, output):
    output.mkdir(exist_ok=False)
    mesa = work / "mesa-stable"
    build_root = build_directory(work)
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
    probe_sha = digest(probe)
    identity = LOCK["mesa"]["patched_tree"] + probe_sha
    if NATIVE:
        identity += digest(KIT / "gpu/orbis-mesa-native.lock.json")
    build_id = hashlib.sha256(identity.encode()).hexdigest()
    flags = ["--target=x86_64-pc-freebsd12-elf", "-D_GNU_SOURCE", "-D__PS4__",
             "-D__ORBIS__", "-D__OPENORBIS__", "-fPIC", "-funwind-tables", "-march=btver2",
             "-fshort-wchar", "--sysroot=" + str(base), "-isystem", str(sysroot / "libc-overlay"),
             "-isystem", str(base / "include"), f"-ffile-prefix-map={work}=/ps4-kit-mesa",
             f"-ffile-prefix-map={runtime}=/ps4-kit-orbis-runtime",
             f"-ffile-prefix-map={KIT}=/ps4-kit", f"-ffile-prefix-map={probe.parent}=/probe"]
    def compile_source(source, name, extra_flags, standard="c11"):
        cpp = source.suffix == ".cpp"
        cpp_flags = ["-nostdinc++", "-isystem", str(sysroot / "include/c++/v1")] if cpp else []
        run(f"clang++-{link.runtime.LLVM_MAJOR}" if cpp else f"clang-{link.runtime.LLVM_MAJOR}", *cpp_flags, *flags, "-std=" + standard,
            *extra_flags, "-c", str(source), "-o", str(output / name))
        link.runtime.read_elf(output / name)

    compile_source(probe, "probe.o",
                   ["-I" + str(mesa / "include"), "-D_POSIX_C_SOURCE=200809L",
                    f'-DPROBE_BUILD_ID="{build_id}"', "-Wall", "-Wextra", "-Wpedantic", "-Werror"])
    require(digest(probe) == probe_sha, "Probe modified during compilation")
    compile_source(KIT / "runtime/ps4_runtime.cpp", "core.o",
                   ["-O2", "-DPS4_KIT_STANDARD_EXEC_MMAP=1"], "c++20")
    compile_source(KIT / "runtime/ps4_thread_dtors.c", "registry.o", ["-O2"])
    compile_source(KIT / "runtime/ps4_dlmalloc.c", "heap.o", ["-O2"], "gnu11")
    native_objects = []
    if NATIVE:
        presenter = KIT / "gpu/orbis-presenter"
        include = ["-I" + str(mesa / "include"), "-O2", "-Wall", "-Wextra", "-Werror"]
        for source, standard in (("presenter.c", "c11"), ("videoout.cpp", "c++20"),
                                 ("mesa_bridge.c", "c11")):
            name = Path(source).stem + "-native.o"
            compile_source(presenter / source, name, include, standard)
            native_objects.append(name)
        compile_source(presenter / "native_probe.c", "native-probe.o",
                       [*include, f'-DPROBE_BUILD_ID="{build_id}"'])
    definitions = link.symbols(run(f"llvm-nm-{link.runtime.LLVM_MAJOR}", "--defined-only", "--extern-only",
                                   "--format=posix", str(output / "core.o")))
    wraps = sorted(n.removeprefix("__wrap_") for n in definitions if n.startswith("__wrap_"))
    target = output / "graphics.elf"
    paths = [str(build_root / name) for name in LOCK["targets"]]
    command = [f"ld.lld-{link.runtime.LLVM_MAJOR}", "-m", "elf_x86_64", "-pie", "--no-undefined",
               "--script", str(c_inputs / "link.x"), "--eh-frame-hdr", "-L" + str(c_inputs / "lib"),
               "-L" + str(interfaces), *[f"--wrap={fn}" for fn in wraps], "-o", str(target),
               str(c_inputs / "lib/crt1.o"), *[str(output / n) for n in
                 ("probe.o", "core.o", "registry.o", "heap.o", *native_objects)], "--start-group",
               *paths[:3], "--whole-archive", paths[3], "--no-whole-archive", *paths[4:],
               str(work / "target-zlib/lib/libz.a"), *map(str, libs), "-lc", "-lm",
               "-lpthread", "-ldl", "-lclang_rt.builtins-x86_64", "-lkernel",
               "-lSceLibcInternal", "-lSceSystemService", "-lSceGnmDriver", "-lSceVideoOut",
               "--end-group"]
    run(*command)
    def inspect(target):
        header = run(f"llvm-readelf-{link.runtime.LLVM_MAJOR}", "-h", str(target))
        require(all(x in header for x in ("ELF64", "DYN (Shared object file)", "X86-64")),
                "Invalid graphics ELF")
        dynamic = run(f"llvm-readelf-{link.runtime.LLVM_MAJOR}", "-d", str(target))
        needed = re.findall(r"Shared library: \[([^\]]+)\]", dynamic)
        names = (*link.INTERFACES, *extra)
        require(set(needed) == set(names) and len(needed) == len(names) and "PIE" in dynamic
                and not re.search(r"\((RPATH|RUNPATH)\)", dynamic), "Unexpected dynamic dependencies")
        imports = link.symbols(run(f"llvm-nm-{link.runtime.LLVM_MAJOR}", "--dynamic", "--undefined-only",
                                   "--format=posix", str(target)))
        require(not any("sceKernelJitCreate" in n or "__cxa_thread_atexit" in n for n in imports),
                "Unexpected JIT or unresolved TLS import")
        providers = {name: link.symbols(run(f"llvm-nm-{link.runtime.LLVM_MAJOR}", "--dynamic", "--defined-only",
                                           "--extern-only", "--format=posix",
                                           str((interfaces if name in extra else c_inputs / "lib") / name)))
                     for name in names}
        mapped = link.import_map(imports, providers)
        require(all(mapped.values()), 'Unattributed dynamic imports: ' + ', '.join(n for n, libs in mapped.items() if not libs))
        tls = [line.strip() for line in run(f"llvm-readelf-{link.runtime.LLVM_MAJOR}", "-lW", str(target)).splitlines()
               if line.strip().startswith("TLS ")]
        require(len(tls) == 1, "Expected TLS program header")
        if NATIVE:
            defined = run(f"llvm-nm-{link.runtime.LLVM_MAJOR}", "--defined-only", "--format=posix", str(target))
            require(all(re.search(r"^" + re.escape(name) + r" [Tt] ", defined, re.M)
                        for name in ("eglCreateWindowSurface", "eglSwapBuffers",
                                     "wsi_orbis_create_surface", "orbis_swap_buffers",
                                     "kp_mesa_open", "kp_mesa_present", "kp_mesa_close")),
                    "Native EGL/presenter implementation missing from link")
        return {"sha256": digest(target), "bytes": target.stat().st_size,
                "needed": needed, "dynamic_import_count": len(imports),
                "strong_import_count": sum(t not in ("w", "v") for t in imports.values()),
                "import_providers": mapped, "tls_program_header": tls[0]}

    pbuffer_elf = inspect(target)
    native_elf = None
    if NATIVE:
        native_target = output / "native-graphics.elf"
        native_command = [str(native_target) if arg == str(target) else
                          str(output / "native-probe.o") if arg == str(output / "probe.o") else arg
                          for arg in command]
        run(*native_command)
        native_elf = inspect(native_target)
    result = {"schema_version": 1, "status": "ELF_LINKED_NOT_EXECUTED",
            "mesa_tree": LOCK["mesa"]["patched_tree"], "patches_replayed": len(LOCK["mesa"]["patch_sha256"]),
            "kit_commit": run("git", "rev-parse", "HEAD").strip(), "probe_sha256": probe_sha,
            "lock_sha256": digest(KIT / "gpu/orbis-mesa.lock.json"), "build_id": build_id,
            "archives": archives, "extra_interfaces_sha256": extra_hashes,
            "elf": pbuffer_elf,
            "hardware_execution": "NOT_PERFORMED", "native_presentation": "NOT_IMPLEMENTED"}
    if NATIVE:
        result.update(native_elf=native_elf, native_lock_sha256=digest(
            KIT / "gpu/orbis-mesa-native.lock.json"),
            native_presentation="IMPLEMENTED_LINKED_NOT_EXECUTED",
            native_objects_sha256={name: digest(output / name) for name in native_objects})
        result["host"] = qualify_native_host(runtime, mesa, output)
    return result


def qualify_native_host(runtime, mesa, output):
    presenter = KIT / "gpu/orbis-presenter"
    module_spec = importlib.util.spec_from_file_location("presenter_qualification", presenter / "qualify.py")
    module = importlib.util.module_from_spec(module_spec)
    module_spec.loader.exec_module(module)
    scenarios = (*module.SCENARIOS, "mesa-success", "mesa-gpu-timeout", "mesa-device-lost",
                 "mesa-status-error", "mesa-submit-error", "mesa-display-timeout",
                 "mesa-close-error", "mesa-quarantine", "mesa-deferred-success",
                 "mesa-deferred-timeout", "mesa-deferred-close-timeout", "mesa-copy-timing")
    common = ["-g", "-O1", "-Wall", "-Wextra", "-Werror", "-fsanitize=address,undefined",
              "-fno-sanitize-recover=all"]
    objects = []
    for name in ("presenter", "mesa_bridge"):
        obj = output / (name + "-host.o")
        run("gcc", "-std=c11", "-Wpedantic", *common, "-I" + str(mesa / "include"),
            "-c", str(presenter / (name + ".c")), "-o", str(obj))
        objects.append(str(obj))
    exe = output / "test-native-bridge"
    run("g++", "-std=c++20", *common, "-DKP_TEST_MESA_BRIDGE", "-I" + str(mesa / "include"),
        "-idirafter", str(runtime / "base/include"), str(presenter / "videoout.cpp"),
        str(presenter / "test_videoout.cpp"), *objects, "-pthread", "-o", str(exe))
    env = dict(os.environ, ASAN_OPTIONS="halt_on_error=1:detect_leaks=1",
               UBSAN_OPTIONS="halt_on_error=1")
    results = {}
    for test in scenarios:
        trial = subprocess.run([str(exe), test], cwd=KIT, env=env, text=True,
                               capture_output=True, timeout=15, check=True)
        require(trial.stdout.strip() == f"PASS {test}" and
                all(line.startswith("Orbis VideoOut ") for line in trial.stderr.splitlines()),
                f"Unexpected host result: {test}")
        if test == "mesa-copy-timing":
            lines = trial.stderr.splitlines()
            require(len(lines) == 1 and
                    re.search(r" compact_frames=42 padded_frames=18 compact_max_us=[0-9]+ padded_max_us=[0-9]+$", lines[0]),
                    "Expected one window with both confirmed copy modes")
        results[test] = "PASS"
    return {"compiler": run("gcc", "--version").splitlines()[0],
            "sanitizers": ["address", "undefined"], "scenarios": results,
            "execution": "HOST_SIMULATED_VIDEOOUT_AND_GPU_FENCE"}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("workspace", "runtime", "c-inputs", "openorbis-archive", "output"):
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("--probe", type=Path, default=KIT / "gpu/egl-probe.c")
    parser.add_argument("--jobs", type=int, default=8)
    parser.add_argument("--mesa-source", type=Path)
    parser.add_argument("--native-videoout", action="store_true")
    args = parser.parse_args()
    probe = args.probe.resolve(strict=True)
    work, runtime, c_inputs, archive, output = (
        getattr(args, name).resolve() for name in
        ("workspace", "runtime", "c_inputs", "openorbis_archive", "output"))
    try:
        require(args.jobs > 0 and not output.exists(), "Use a fresh output directory and positive job count")
        if args.native_videoout:
            load_native()
        verify_inputs(work, runtime, c_inputs, archive, args.mesa_source)
        build(work, runtime, c_inputs, args.jobs)
        result = qualify(work, runtime, c_inputs, archive, probe, output)
        result["headers_lock_sha256"] = digest(KIT / "toolchain/orbis-abi.lock.json")
        (output / "evidence.json").write_text(json.dumps(result, indent=2) + "\n")
        print(json.dumps({k: v for k, v in result["elf"].items() if k != "import_providers"}, indent=2))
        if NATIVE:
            print("Native ELF:", result["native_elf"]["sha256"])
            print("Host scenarios:", len(result["host"]["scenarios"]))
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        if isinstance(error, subprocess.CalledProcessError) and error.output:
            print(error.output)
        if isinstance(error, subprocess.CalledProcessError) and error.stderr:
            print(error.stderr)
        parser.exit(1, f"Graphics qualification failed: {error}\n")
