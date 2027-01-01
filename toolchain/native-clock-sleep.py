#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Replace the exact broken clock_nanosleep member in an isolated export."""
import hashlib
from pathlib import Path
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
MEMBER = "clock_nanosleep.lo"
SHA = "c8f196ac34c4588f1228f3e26545f3c36dd94f9c51ea5dc3403313ac23924315"


def command(*args, **kwargs):
    return subprocess.check_output(list(map(str, args)), **kwargs)


def apply(sdk, llvm_major):
    sdk = sdk.resolve(strict=True)
    lib = sdk / "lib/libc.a"
    ar, nm, cc = (f"llvm-ar-{llvm_major}", f"llvm-nm-{llvm_major}", f"clang-{llvm_major}")
    before = command(ar, "t", lib, text=True).splitlines()
    if before.count(MEMBER) != 1:
        raise ValueError("Membre clock_nanosleep absent ou ambigu")
    original = command(ar, "p", lib, MEMBER)
    if hashlib.sha256(original).hexdigest() != SHA:
        raise ValueError("Membre clock_nanosleep inattendu")
    with tempfile.TemporaryDirectory(prefix="ps4-kit-clock-sleep-") as directory:
        root = Path(directory)
        old = root / MEMBER
        old.write_bytes(original)
        def definitions(path):
            return {row.split()[-1]: row.split()[-2] for row in command(
                nm, "--defined-only", "--extern-only", path, text=True).splitlines() if row}
        expected = {"__clock_nanosleep": "T", "clock_nanosleep": "W"}
        if definitions(old) != expected:
            raise ValueError("Contrat de symboles clock_nanosleep inattendu")
        obj = root / "clock-nanosleep-native.o"
        subprocess.run([cc, "--target=x86_64-pc-freebsd12-elf", "--sysroot="+str(sdk),
                        "-isystem", str(sdk/"libc-overlay"), "-isystem", str(sdk/"include"),
                        "-D_POSIX_C_SOURCE=200809L", "-std=c11", "-O2", "-fPIC",
                        "-ffunction-sections", "-fdata-sections", "-Wall", "-Wextra", "-Werror",
                        "-c", str(HERE/"native-clock-sleep.c"), "-o", str(obj)], check=True)
        if definitions(obj) != expected:
            raise ValueError("Contrat de symboles clock_nanosleep modifié")
        symbols = command(f"llvm-readelf-{llvm_major}", "-Ws", obj, text=True)
        if not any(row.split()[-1:] == ["__clock_nanosleep"] and "HIDDEN" in row
                   for row in symbols.splitlines()):
            raise ValueError("Visibilité de l'alias interne modifiée")
        replacement_hash = hashlib.sha256(obj.read_bytes()).hexdigest()
        # Nothing except the audited member is removed.
        subprocess.run([ar, "d", str(lib), MEMBER], check=True)
        subprocess.run([ar, "rcsD", str(lib), str(obj)], check=True)
    after = command(ar, "t", lib, text=True).splitlines()
    if after != [name for name in before if name != MEMBER]+["clock-nanosleep-native.o"]:
        raise ValueError("Inventaire de la libc inattendu après correction horloge")
    return {"removed_member_sha256": SHA, "replacement_sha256": replacement_hash,
            "archive_sha256": hashlib.sha256(lib.read_bytes()).hexdigest()}
