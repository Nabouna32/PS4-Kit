#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Installer uniquement les outils hôte LLVM du verrou officiel, sans sudo."""
import argparse
import hashlib
import os
from pathlib import Path, PurePosixPath
import runpy
import subprocess
import tarfile
import tempfile

HERE = Path(__file__).resolve().parent
TOOLS = ("clang", "clang++", "ld.lld", "llvm-ar", "llvm-ranlib",
         "llvm-nm", "llvm-readelf", "llvm-objdump", "llvm-objcopy",
         "llvm-strip", "llvm-strings", "llvm-mc", "llvm-dwarfdump",
         "llvm-symbolizer")
# Les commandes LLVM sont parfois des liens vers ces binaires communs.
BACKENDS = ("lld", "llvm-readobj")


def install(archive, output):
    lock = dict(line.split("=", 1) for line in
                (HERE / "orbis-runtime.lock").read_text().splitlines() if line)
    version = lock["LLVM_VERSION"]
    major = version.split(".")[0]
    prefix = f"LLVM-{version}-Linux-X64"
    stage = output.with_name(output.name + ".partial")
    if output.exists() or output.is_symlink() or stage.exists() or stage.is_symlink():
        raise ValueError("Installation ou candidat déjà présent : vérifier avant toute reprise")
    if not output.parent.is_dir() or output.parent.resolve() != output.parent:
        raise ValueError("Parent de l'installation non canonique")
    with archive.open("rb") as stream:
        if hashlib.file_digest(stream, "sha256").hexdigest() != lock["LLVM_HOST_LINUX_X64_SHA256"]:
            raise ValueError("Empreinte de l'archive LLVM hôte incorrecte")
    stage.mkdir()
    wanted = {f"bin/{name}" for name in (*TOOLS, *BACKENDS, f"clang-{major}")}
    process = subprocess.Popen(["zstd", "-q", "-d", "-c", "-M1200M", str(archive)],
                               stdout=subprocess.PIPE)
    try:
        with tarfile.open(fileobj=process.stdout, mode="r|") as source:
            for member in source:
                parts = PurePosixPath(member.name).parts
                if not parts or parts[0] != prefix or ".." in parts:
                    raise ValueError(f"Membre LLVM inattendu : {member.name}")
                relative = PurePosixPath(*parts[1:]).as_posix()
                if not (relative in wanted or relative.startswith(("lib/clang/", "share/"))):
                    continue
                if member.islnk():
                    raise ValueError(f"Lien dur inattendu : {member.name}")
                member.name = relative
                source.extract(member, stage, filter="data")
        process.stdout.read()
        if process.wait():
            raise ValueError("Décompression LLVM incomplète")
    finally:
        if process.poll() is None:
            process.terminate()
            process.wait()
    binary = stage / "bin"
    for name in TOOLS:
        native = binary / name
        alias = binary / f"{name}-{major}"
        if not native.is_file():
            raise ValueError(f"Outil absent : {native}")
        if not alias.exists():
            alias.symlink_to(name)
        text = subprocess.check_output([alias, "--version"], text=True, timeout=30)
        if version not in text:
            raise ValueError(f"Version inattendue : {alias}")
    resource = Path(subprocess.check_output([binary / "clang", "--print-resource-dir"],
                                            text=True).strip())
    if not resource.is_dir() or not resource.is_relative_to(stage):
        raise ValueError("Ressources Clang absentes de l'installation")
    with tempfile.TemporaryDirectory(prefix="kit-llvm-check-") as directory:
        obj = Path(directory) / "wchar.o"
        subprocess.run([binary / f"clang++-{major}", "-x", "c++", "-c", "-",
                        "--target=x86_64-pc-freebsd12-elf", "-march=btver2",
                        "-fshort-wchar", "-o", obj], check=True,
                       input="static_assert(sizeof(wchar_t) == 2); int probe() { return 0; }",
                       text=True)
        elf = subprocess.check_output([binary / f"llvm-readelf-{major}", "-h", obj], text=True)
        if "FreeBSD" not in elf or "REL (Relocatable file)" not in elf:
            raise ValueError("Objet Orbis wchar16 non reconnu")
    stage.rename(output)
    print(f"LLVM hôte {version} : outils et objet Orbis wchar16 vérifiés ; {output}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--archive", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    output = args.output.absolute()
    # Majorant conservateur de l'archive officielle complète ; l'extraction
    # n'écrit que les outils, ressources Clang et informations partagées.
    os.environ["PS4_KIT_DISK_GUARD"] = "required"
    admit = runpy.run_path(str(HERE.parent / "scripts/disk_guard.py"))["admit_build"]
    admit(output, lambda: 13_000_000_000)
    try:
        install(args.archive.resolve(strict=True), output)
    except (OSError, ValueError, tarfile.TarError, subprocess.SubprocessError) as error:
        parser.exit(1, f"Installation LLVM refusée : {error}\n")


if __name__ == "__main__":
    main()
