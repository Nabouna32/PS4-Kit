#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Remove only the qualified lstat stub; preserve the lstat64 entry."""
import argparse
import hashlib
from pathlib import Path
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
STUB_SHA = "80263ce425198ac7f86b0a4020d4be9b64bd3518e205fc55542ad37f57455c7e"


def command(*args, **kwargs):
    return subprocess.check_output(list(map(str, args)), **kwargs)


def apply(sdk, llvm_major):
    sdk = sdk.resolve(strict=True)
    lib = sdk / "lib/libc.a"
    ar, nm, cc = (f"llvm-ar-{llvm_major}", f"llvm-nm-{llvm_major}", f"clang-{llvm_major}")
    native = command(f"llvm-readelf-{llvm_major}", "--dyn-syms", "-W", sdk / "lib/libkernel.so",
                     text=True)
    if not any(row.split()[-1:] == ["lstat"] and "GLOBAL" in row and "UND" not in row
               for row in native.splitlines()):
        raise ValueError("Import natif lstat absent du libkernel qualifié")
    original = command(ar, "p", lib, "lstat.lo")
    if hashlib.sha256(original).hexdigest() != STUB_SHA:
        raise ValueError("Membre libc lstat inattendu")
    with tempfile.TemporaryDirectory(prefix="ps4-kit-lstat-") as directory:
        root = Path(directory)
        old = root / "lstat.lo"
        old.write_bytes(original)
        definitions = {line.split()[-1] for line in command(nm, "--defined-only", old,
                                                           text=True).splitlines() if line}
        if definitions != {"lstat", "lstat64"}:
            raise ValueError("Contrat des symboles du membre lstat modifié")
        obj = root / "lstat64-native.o"
        subprocess.run([cc, "--target=x86_64-pc-freebsd12-elf", "--sysroot=" + str(sdk),
                        "-isystem", str(sdk / "libc-overlay"), "-isystem", str(sdk / "include"),
                        "-O2", "-fPIC", "-Wall", "-Wextra", "-Werror", "-fshort-wchar",
                        "-c", str(HERE / "native-lstat64.c"), "-o", str(obj)], check=True)
        definitions = command(nm, "--defined-only", obj, text=True)
        undefined = command(nm, "--undefined-only", obj, text=True)
        if not (definitions.split()[-2:] == ["W", "lstat64"] and
                undefined.split()[-2:] == ["U", "lstat"]):
            raise ValueError("Contrat de l’alias lstat64 inattendu")
        # Work on the isolated export, not the current SDK. Every other
        # object stays byte-for-byte identical; reindex deterministically.
        subprocess.run([ar, "d", str(lib), "lstat.lo"], check=True)
        subprocess.run([ar, "rcsD", str(lib), str(obj)], check=True)
    return {"removed_member_sha256": STUB_SHA,
            "archive_sha256": hashlib.sha256(lib.read_bytes()).hexdigest()}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--candidate", required=True, type=Path)
    parser.add_argument("--llvm-major", required=True)
    args = parser.parse_args()
    if args.candidate.name != "ps4-kit-candidate":
        parser.error("Le SDK actif ne doit jamais être modifié")
    print(apply(args.candidate, args.llvm_major))
