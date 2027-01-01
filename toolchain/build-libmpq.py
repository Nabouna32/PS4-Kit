#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Construire un candidat statique libmpq sans modifier les fournisseurs actifs."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import runpy
import shutil
import subprocess
import tarfile

HERE = Path(__file__).resolve().parent
LOCK = HERE / "libmpq.lock.json"


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def run(command, cwd, env, log):
    with log.open("wb") as stream:
        result = subprocess.run(command, cwd=cwd, env=env, stdout=stream, stderr=subprocess.STDOUT)
    if result.returncode:
        print(log.read_text(errors="replace")[-6000:])
        raise RuntimeError(f"Échec {command[0]} ({result.returncode})")


def install_metadata(prefix, mode, lock, identities, sdksha=None):
    shutil.copyfile(LOCK,prefix/"share/libmpq.lock.json")
    (prefix/"share/libmpq-profile").write_text(mode+"\n")
    (prefix/"share/libmpq-dependencies.json").write_text(json.dumps(identities,sort_keys=True,indent=2)+"\n")
    if sdksha is not None:
        (prefix/"share/sdk-manifest.sha256").write_text(sdksha+"\n")
    dollar = chr(36)
    (prefix/"lib/pkgconfig/libmpq.pc").write_text(
        "prefix="+dollar+"{pcfiledir}/../..\nlibdir="+dollar+"{prefix}/lib\nincludedir="+dollar+"{prefix}/include\n"
        "Name: libmpq\nDescription: MPQ archive library\nVersion: "+lock["version"]+
        "\nLibs: -L"+dollar+"{libdir} -lmpq\nRequires.private: liblzma bzip2 zlib\nCflags: -I"+dollar+"{includedir}\n")
    cmake_dir = prefix/"lib/cmake/LibMPQ"
    cmake_dir.mkdir(parents=True, exist_ok=True)
    for name in ("LibMPQConfig.cmake", "LibMPQConfigVersion.cmake"):
        shutil.copyfile(HERE/name, cmake_dir/name)


def write_manifest(prefix):
    manifest = prefix/"share/libmpq-artifacts.sha256"
    files = sorted(f for f in prefix.rglob("*") if f.is_file() and f!=manifest)
    manifest.write_text("".join(f"{digest(f)}  {f.relative_to(prefix)}\n" for f in files))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mode", choices=("host", "debug", "release"))
    parser.add_argument("sdk", type=Path)
    parser.add_argument("archive", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    sdk, archive, out = args.sdk, args.archive, args.out
    for path in (sdk, archive, out):
        if not path.is_absolute() or path.resolve() != path:
            raise ValueError(f"Chemin non canonique : {path}")
    if (out.exists() or out.is_symlink() or not out.parent.is_dir()
            or out.is_relative_to(sdk) or any((parent/"sdk-manifest.json").exists() for parent in out.parents)):
        raise ValueError("Sortie déjà présente ou parent absent")
    lock = json.loads(LOCK.read_text())
    if digest(archive) != lock["sha256"]:
        raise ValueError("Source libmpq différente")
    mode = args.mode
    runtime = dict(line.split("=", 1) for line in (HERE/"orbis-runtime.lock").read_text().splitlines()
                   if "=" in line and not line.startswith("#"))
    llvm = sdk.parent/("llvm-"+runtime["LLVM_VERSION"])/"bin"
    codec = runpy.run_path(str(HERE/"libzip-codec-providers.py"))
    compression = json.loads((HERE/"libzip.lock.json").read_text())
    roots, identities = {}, {}
    if mode == "host":
        zsha = compression["host_zlib_manifest_sha256"]
        zlib = sdk.parent/"ps4-kit-zlib"/zsha/"host"
        zmanifest = zlib/"share/zlib-artifacts.sha256"
        if digest(zmanifest) != zsha:
            raise ValueError("zlib hôte différente")
        subprocess.run(["sha256sum", "--quiet", "-c", str(zmanifest)], cwd=zlib, check=True)
        for family in ("bzip2", "liblzma"):
            record = compression["rich_codecs"]["providers"][mode][family]
            root, _ = codec["resolve_one"](sdk, mode, family, record)
            roots[family] = root
            identities[family] = record["sha256"]
        cc = llvm/"clang"
        cflags = "-O2 -g0 -fPIC"
        configure_host = []
    else:
        zlib = sdk
        sdksha = digest(sdk/"sdk-manifest.json")
        subprocess.run(["python3", "-B", str(HERE/"verify-orbis-sdk.py"), "--output",
                        str(sdk), "--expect-manifest-sha256", sdksha], check=True)
        for family in ("bzip2", "liblzma"):
            record = codec["qualify_independent"](sdk, mode, family)
            roots[family] = Path(record["prefix"])
            identities[family] = record["manifest_sha256"]
        cc = sdk/"bin/ps4-kit-cc"
        cflags = "-O0 -g -fPIC" if mode == "debug" else "-O2 -fPIC"
        configure_host = ["--host=x86_64-unknown-freebsd12"]
    identities["zlib"] = {name: digest(zlib/name) for name in ("lib/libz.a", "include/zlib.h", "include/zconf.h")}
    deps = [zlib, roots["bzip2"], roots["liblzma"]]
    archives = [deps[0]/"lib/libz.a", deps[1]/"lib/libbz2.a", deps[2]/"lib/liblzma.a"]
    for dependency in archives:
        with dependency.open("rb") as stream:
            if stream.read(8) != b"!<arch>\n":
                raise ValueError(f"Archive non statique : {dependency}")
    out.mkdir()
    with tarfile.open(archive) as source:
        source.extractall(out, filter="data")
    src = out/("libmpq-"+lock["version"])
    for name, sha in lock["license_files"].items():
        if digest(src/name) != sha:
            raise ValueError("Notice différente : "+name)
    build = out/"build"
    build.mkdir()
    excluded = {"CC","CXX","CFLAGS","CXXFLAGS","CPPFLAGS","LDFLAGS","LIBS","PKG_CONFIG_PATH",
                "PKG_CONFIG_LIBDIR","PKG_CONFIG_SYSROOT_DIR","CPATH","C_INCLUDE_PATH",
                "CPLUS_INCLUDE_PATH","LIBRARY_PATH","PS4_KIT_MODE"}
    env = {k:v for k,v in os.environ.items() if k not in excluded}
    env.update(PATH=str(llvm)+":/usr/bin:/bin", CC=str(cc), AR=str(llvm/"llvm-ar"), RANLIB=str(llvm/"llvm-ranlib"),
               NM=str(llvm/"llvm-nm"), STRIP=str(llvm/"llvm-strip"),
               CFLAGS=f"{cflags} -fmacro-prefix-map={src}=libmpq-{lock['version']}",
               CPPFLAGS=" ".join("-I"+str(d/"include") for d in deps),
               LDFLAGS=" ".join("-L"+str(d/"lib") for d in deps), LC_ALL="C")
    if mode != "host":
        env["PS4_KIT_MODE"] = mode
    run([str(src/"configure"), *configure_host, "--prefix=/usr","--libdir=/usr/lib",
         "--enable-static","--disable-shared","--disable-dependency-tracking","--disable-fuzzing"],
        build, env, out/"configure.log")
    run(["make","-C","src","-j4"], build, env, out/"build.log")
    library = build/"src/.libs/libmpq.a"
    prefix = out/"prefix"
    for folder in ("lib/pkgconfig","include/libmpq","share/licenses/libmpq"):
        (prefix/folder).mkdir(parents=True, exist_ok=True)
    shutil.copyfile(library,prefix/"lib/libmpq.a")
    shutil.copyfile(src/"include/libmpq/mpq.h",prefix/"include/libmpq/mpq.h")
    for name in lock["license_files"]:
        shutil.copyfile(src/name,prefix/"share/licenses/libmpq"/name)
    install_metadata(prefix, mode, lock, identities, sdksha if mode != "host" else None)
    witness = out/("witness" if mode=="host" else "witness.elf")
    run([str(cc),"-std=c99","-I"+str(prefix/"include"),str(HERE/"test-libmpq.c"),
         str(prefix/"lib/libmpq.a"),*(str(a) for a in reversed(archives)),"-o",str(witness)],
        out,env,out/"link.log")
    cxx = llvm/"clang++" if mode == "host" else sdk/"bin/ps4-kit-c++"
    witness_cxx = out/"witness-cxx"
    run([str(cxx),"-std=c++17","-x","c++","-I"+str(prefix/"include"),str(HERE/"test-libmpq.c"),
         "-x","none",str(prefix/"lib/libmpq.a"),*(str(a) for a in reversed(archives)),
         "-o",str(witness_cxx)], out, env, out/"link-cxx.log")
    if mode=="host":
        run([str(witness),str(out/"ordinary.mpq")],out,env,out/"witness.log")
        run([str(witness_cxx),str(out/"ordinary-cxx.mpq")],out,env,out/"witness-cxx.log")
    write_manifest(prefix)
    print(mode, "archive", digest(prefix/"lib/libmpq.a"), "C witness", digest(witness),
          "C++ witness", digest(witness_cxx))


if __name__ == "__main__":
    main()
