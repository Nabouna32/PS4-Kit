#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Préparer les bibliothèques audio Xiph statiques H/D/R."""
import argparse
import fcntl
import hashlib
import json
import os
from pathlib import Path
import runpy
import shutil
import subprocess
import tarfile
import tempfile

LLVM_MAJOR = dict(line.split("=", 1) for line in (Path(__file__).resolve().parents[1] / "toolchain/orbis-runtime.lock").read_text().splitlines() if line)["LLVM_VERSION"].split(".")[0]

HERE = Path(__file__).resolve().parent
VERIFY = runpy.run_path(str(HERE / "verify-orbis-sdk.py"))["verify"]
LIBS = {"ogg": ["ogg"], "vorbis": ["vorbis", "vorbisenc", "vorbisfile"],
        "opus": ["opus"], "opusfile": ["opusfile"], "flac": ["FLAC", "FLAC++"]}
PARENTS = {"vorbis": ["ogg"], "opusfile": ["ogg", "opus"], "flac": ["ogg"]}


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def inventory(root):
    files = {}
    for path in sorted(root.rglob("*")):
        if path.is_symlink() or not (path.is_dir() or path.is_file()):
            raise ValueError(f"Fichier redirigé ou invalide : {path}")
        if path.is_file():
            files[path.relative_to(root).as_posix()] = digest(path)
    return files


def run(*command, cwd=None):
    subprocess.run(command, cwd=cwd, check=True)


def compile_port(name, src, tmp, stage, deps, sdk, jobs, mode, pin):
    include = stage / "include"
    lib = stage / "lib"
    lib.mkdir(parents=True)
    cc = f"clang-{LLVM_MAJOR}" if mode == "host" else sdk / "bin/ps4-kit-cc"
    cxx = f"clang++-{LLVM_MAJOR}" if mode == "host" else sdk / "bin/ps4-kit-c++"
    env = os.environ
    for var in ("CC", "CXX", "CFLAGS", "CXXFLAGS", "CPPFLAGS", "LDFLAGS", "LIBS",
                "PKG_CONFIG_PATH", "PKG_CONFIG_LIBDIR", "PKG_CONFIG_SYSROOT_DIR", "CPATH",
                "C_INCLUDE_PATH", "CPLUS_INCLUDE_PATH", "LIBRARY_PATH"):
        env.pop(var, None)
    env["LC_ALL"] = "C"
    if name == "opusfile":
        # API locale uniquement, sans le client HTTP ni ses dépendances TLS.
        audio = deps["opus"] / "include/opus"
        sources = [src / "src" / f"{n}.c" for n in ("info", "internal", "opusfile", "stream")]
        run(cc, "-fPIC", "-I", audio, "-I", deps["ogg"] / "include",
            "-I", src / "include", "-c", *sources, cwd=tmp)
        run(f"llvm-ar-{LLVM_MAJOR}", "rcs", lib / "libopusfile.a", *(s.with_suffix(".o").name for s in sources), cwd=tmp)
        (include / "opus").mkdir(parents=True)
        shutil.copyfile(src / "include/opusfile.h", include / "opus/opusfile.h")
    else:
        build, dest = tmp / "build", tmp / "install"
        options = ["-DBUILD_SHARED_LIBS=OFF", "-DBUILD_TESTING=OFF",
                   "-DCMAKE_POSITION_INDEPENDENT_CODE=ON"]
        if name == "ogg":
            options.append("-DINSTALL_DOCS=OFF")
        if name == "opus":
            options.extend(["-DOPUS_BUILD_SHARED_LIBRARY=OFF", "-DOPUS_BUILD_TESTING=OFF",
                            "-DOPUS_BUILD_PROGRAMS=OFF", "-DOPUS_ENABLE_FLOAT_API=ON",
                            "-DOPUS_DRED=OFF", "-DOPUS_OSCE=OFF", "-DOPUS_DEEP_PLC=OFF",
                            "-DOPUS_X86_PRESUME_AVX2=OFF"])

        if name == "vorbis":
            options.append("-DCMAKE_POLICY_VERSION_MINIMUM=3.5")
        if name == "flac":
            options.extend(["-DBUILD_CXXLIBS=ON", "-DBUILD_PROGRAMS=OFF", "-DBUILD_EXAMPLES=OFF",
                            "-DBUILD_DOCS=OFF", "-DINSTALL_MANPAGES=OFF", "-DWITH_OGG=ON"])
        if "ogg" in deps:
            ogg = deps["ogg"]
            options.extend([f"-DOGG_INCLUDE_DIR={ogg}/include", f"-DOGG_LIBRARY={ogg}/lib/libogg.a"])
        compiler = ([f"-DCMAKE_C_COMPILER={cc}", f"-DCMAKE_CXX_COMPILER={cxx}"] if mode == "host"
                    else [f"-DCMAKE_TOOLCHAIN_FILE={sdk}/cmake/ps4-kit.cmake"])
        run("cmake", "-S", src, "-B", build, "-G", "Ninja",
            f"-DCMAKE_BUILD_TYPE={'Debug' if mode == 'debug' else 'Release'}",
            f"-DCMAKE_INSTALL_PREFIX={dest}", "-DCMAKE_INSTALL_LIBDIR=lib", *compiler, *options)
        run("cmake", "--build", build, "--parallel", str(jobs))
        run("cmake", "--install", build)
        headers = "FLAC" if name == "flac" else name
        shutil.copytree(dest / "include" / headers, include / headers)
        if name == "flac":
            shutil.copytree(dest / "include/FLAC++", include / "FLAC++")
        for archive in LIBS[name]:
            shutil.copyfile(dest / "lib" / f"lib{archive}.a", lib / f"lib{archive}.a")
    notice = "COPYING.Xiph" if name == "flac" else "COPYING"
    if digest(src / notice) != pin["license_sha256"]:
        raise ValueError(f"Notice différente : {name}")
    shutil.copyfile(src / notice, stage / notice)



def prepare(args):
    if args.jobs < 1:
        raise ValueError("Nombre de tâches positif requis")
    mode = args.mode or os.environ.get("PS4_KIT_MODE", "debug")
    if mode not in ("host", "debug", "release"):
        raise ValueError("Profil Xiph inconnu")
    if mode == "host":
        os.environ.pop("PS4_KIT_MODE", None)
    else:
        if os.environ.get("PS4_KIT_MODE", mode) != mode:
            raise ValueError("Profil Xiph différent du profil cible")
        os.environ["PS4_KIT_MODE"] = mode
    sdk, out = args.sdk.resolve(strict=True), args.output.absolute()
    if out.resolve() != out or out.is_relative_to(sdk) or sdk.is_relative_to(out):
        raise ValueError("Dossier distinct du SDK et sans redirection requis")
    data = VERIFY(sdk)
    pins = json.loads((HERE / "xiph.lock.json").read_text())
    archives = {}
    for name in LIBS:
        url, expected = pins[name]["url"], pins[name]["sha256"]
        path = args.archives / Path(url).name
        if not path.is_file() or digest(path) != expected:
            raise ValueError(f"Archive absente ou altérée : https://downloads.xiph.org/releases/{url}")
        archives[name] = path
    out.mkdir(parents=True, exist_ok=True)
    fd = os.open(out / ".xiph.lock", os.O_RDWR | os.O_CREAT | os.O_NOFOLLOW, 0o600)
    with os.fdopen(fd, "r+") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        sdk_manifest = digest(sdk / "sdk-manifest.json")
        host_compilers = [subprocess.check_output([c, "--version"], text=True)
                          for c in (f"clang-{LLVM_MAJOR}", f"clang++-{LLVM_MAJOR}")] if mode == "host" else []
        base = [sdk_manifest, digest(Path(__file__)), digest(HERE / "xiph.lock.json"),
                mode, host_compilers]
        ports = {}
        for name in LIBS:
            deps = {k: ports[k] for k in PARENTS.get(name, [])}
            key = hashlib.sha256(json.dumps([base, pins[name], [p.parent.name for p in deps.values()]],
                                            sort_keys=True).encode()).hexdigest()
            target = out / f"{name}-{key}"
            if target.is_symlink():
                raise ValueError(f"Composant redirigé : {name}")
            if target.exists():
                receipt = target / "files.json"
                if receipt.is_symlink() or not receipt.is_file() or (target / "port").is_symlink():
                    raise ValueError(f"Composant non identifié : {name}")
                files = inventory(target / "port")
                if not files or files != json.loads(receipt.read_text()):
                    raise ValueError(f"Composant altéré : {name}")
                print(f"Cache vérifié : {name}", flush=True)
            else:
                print(f"Compilation : {name}", flush=True)
                with tempfile.TemporaryDirectory(dir=out) as folder:
                    tmp = Path(folder)
                    stage = tmp / "package/port"
                    with archives[name].open("rb") as stream:
                        if hashlib.file_digest(stream, "sha256").hexdigest() != pins[name]["sha256"]:
                            raise ValueError("Archive modifiée pendant la préparation")
                        stream.seek(0)
                        with tarfile.open(fileobj=stream) as archive:
                            archive.extractall(tmp / "src", filter="data")
                    src = tmp / "src" / archives[name].name.split(".tar.")[0]
                    compile_port(name, src, tmp, stage, deps, sdk, args.jobs, mode, pins[name])
                    (stage.parent / "files.json").write_text(json.dumps(inventory(stage), indent=2))
                    stage.parent.rename(target)
            ports[name] = target / "port"
        return ports


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("sdk", "archives", "output"):
        parser.add_argument("--" + key, type=Path, required=True)
    parser.add_argument("--jobs", type=int, default=6)
    parser.add_argument("--mode", choices=("host", "debug", "release"))
    try:
        for name, path in prepare(parser.parse_args()).items():
            print(name, path)
    except (OSError, ValueError, tarfile.TarError, subprocess.CalledProcessError) as error:
        parser.error(str(error))
