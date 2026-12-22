#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Préparer les bibliothèques audio Xiph statiques pour le Kit en Debug."""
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

HERE = Path(__file__).resolve().parent
VERIFY = runpy.run_path(str(HERE / "verify-orbis-sdk.py"))["verify"]
LIBS = {"ogg": ["ogg"], "vorbis": ["vorbis", "vorbisenc", "vorbisfile"],
        "opus": ["opus"], "opusfile": ["opusfile"], "flac": ["FLAC"]}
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


def compile_port(name, src, tmp, stage, deps, sdk, jobs):
    include = stage / "include"
    lib = stage / "lib"
    lib.mkdir(parents=True)
    if name == "opusfile":
        # API locale uniquement, sans le client HTTP ni ses dépendances TLS.
        audio = deps["opus"] / "include/opus"
        sources = [src / "src" / f"{n}.c" for n in ("info", "internal", "opusfile", "stream")]
        run(sdk / "bin/ps4-kit-cc", "-I", audio, "-I", deps["ogg"] / "include",
            "-I", src / "include", "-c", *sources, cwd=tmp)
        run("llvm-ar-22", "rcs", lib / "libopusfile.a", *(s.with_suffix(".o").name for s in sources), cwd=tmp)
        (include / "opus").mkdir(parents=True)
        shutil.copyfile(src / "include/opusfile.h", include / "opus/opusfile.h")
    else:
        build, dest = tmp / "build", tmp / "install"
        options = ["-DBUILD_SHARED_LIBS=OFF", "-DBUILD_TESTING=OFF"]
        if name == "vorbis":
            options.append("-DCMAKE_POLICY_VERSION_MINIMUM=3.5")
        if name == "flac":
            options.extend(["-DBUILD_CXXLIBS=OFF", "-DBUILD_PROGRAMS=OFF", "-DBUILD_EXAMPLES=OFF",
                            "-DBUILD_DOCS=OFF", "-DINSTALL_MANPAGES=OFF", "-DWITH_OGG=ON"])
        if "ogg" in deps:
            ogg = deps["ogg"]
            options.extend([f"-DOGG_INCLUDE_DIR={ogg}/include", f"-DOGG_LIBRARY={ogg}/lib/libogg.a"])
        run("cmake", "-S", src, "-B", build, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Debug",
            f"-DCMAKE_TOOLCHAIN_FILE={sdk}/cmake/ps4-kit.cmake", f"-DCMAKE_INSTALL_PREFIX={dest}",
            "-DCMAKE_INSTALL_LIBDIR=lib", *options)
        run("cmake", "--build", build, "--parallel", str(jobs))
        run("cmake", "--install", build)
        headers = "FLAC" if name == "flac" else name
        shutil.copytree(dest / "include" / headers, include / headers)
        for archive in LIBS[name]:
            shutil.copyfile(dest / "lib" / f"lib{archive}.a", lib / f"lib{archive}.a")
    notice = "COPYING.Xiph" if name == "flac" else "COPYING"
    shutil.copyfile(src / notice, stage / notice)


def prepare(args):
    if args.jobs < 1 or os.environ.get("PS4_KIT_MODE", "debug") != "debug":
        raise ValueError("Debug et nombre de tâches positif requis")
    os.environ["PS4_KIT_MODE"] = "debug"
    sdk, out = args.sdk.resolve(strict=True), args.output.absolute()
    if out.resolve() != out or out.is_relative_to(sdk) or sdk.is_relative_to(out):
        raise ValueError("Dossier distinct du SDK et sans redirection requis")
    data = VERIFY(sdk)
    pins = json.loads((HERE / "xiph.lock.json").read_text())
    archives = {}
    for name in LIBS:
        url, expected = pins[name]
        path = args.archives / Path(url).name
        if not path.is_file() or digest(path) != expected:
            raise ValueError(f"Archive absente ou altérée : https://downloads.xiph.org/releases/{url}")
        archives[name] = path
    out.mkdir(parents=True, exist_ok=True)
    fd = os.open(out / ".xiph.lock", os.O_RDWR | os.O_CREAT | os.O_NOFOLLOW, 0o600)
    with os.fdopen(fd, "r+") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        sdk_files = {p: v for p, v in data["files"].items()
                     if not p.startswith(("licenses/", "lib/release/")) and p != "lib/kit-core.o"}
        base = [str(sdk), sdk_files, digest(Path(__file__)), "debug"]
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
                        if hashlib.file_digest(stream, "sha256").hexdigest() != pins[name][1]:
                            raise ValueError("Archive modifiée pendant la préparation")
                        stream.seek(0)
                        with tarfile.open(fileobj=stream) as archive:
                            archive.extractall(tmp / "src", filter="data")
                    src = tmp / "src" / archives[name].name.split(".tar.")[0]
                    compile_port(name, src, tmp, stage, deps, sdk, args.jobs)
                    (stage.parent / "files.json").write_text(json.dumps(inventory(stage), indent=2))
                    stage.parent.rename(target)
            ports[name] = target / "port"
        return ports


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("sdk", "archives", "output"):
        parser.add_argument("--" + key, type=Path, required=True)
    parser.add_argument("--jobs", type=int, default=6)
    try:
        for name, path in prepare(parser.parse_args()).items():
            print(name, path)
    except (OSError, ValueError, tarfile.TarError, subprocess.CalledProcessError) as error:
        parser.error(str(error))
