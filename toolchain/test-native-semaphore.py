#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""POSIX host probe and isolated SDK native-provider link checks."""
import argparse
import hashlib
import os
from pathlib import Path
import runpy
import shlex
import shutil
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
API = runpy.run_path(str(HERE / "native-semaphore.py"))
SOURCE = HERE / "test-native-semaphore.c"


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def host(root):
    host = root / "host"
    subprocess.run(["cc", "-D_POSIX_C_SOURCE=200809L", "-std=c11",
                    "-Wall", "-Wextra", "-Werror", "-pthread", SOURCE,
                    "-o", host], check=True)
    subprocess.run([host, "named"], check=True, timeout=5)


def target(root, sdk):
    major = (sdk / "llvm-version.txt").read_text().split(".")[0]
    candidate = root / "candidate"
    (candidate / "lib").mkdir(parents=True)
    original = sdk / "lib/libc.a"
    lib = candidate / "lib/libc.a"
    original_hash = digest(original)
    shutil.copyfile(original, lib)
    shutil.copyfile(sdk / "lib/libkernel.so", candidate / "lib/libkernel.so")
    ar = f"llvm-ar-{major}"
    def members(path):
        return subprocess.check_output([ar, "t", path], text=True).splitlines()
    before = members(lib)
    # Verify failure is non-destructive before attempting the valid selection.
    invalid = root / "invalid"
    (invalid / "lib").mkdir(parents=True)
    shutil.copyfile(lib, invalid / "lib/libc.a")
    shutil.copyfile(candidate / "lib/libkernel.so", invalid / "lib/libkernel.so")
    subprocess.run([ar, "d", invalid / "lib/libc.a", "sem_post.lo"], check=True)
    invalid_hash = digest(invalid / "lib/libc.a")
    try:
        API["apply"](invalid, major)
    except ValueError:
        pass
    else:
        raise AssertionError("Une archive incomplète doit être refusée")
    assert digest(invalid / "lib/libc.a") == invalid_hash
    proof = API["apply"](candidate, major)
    assert members(lib) == [name for name in before if name not in API["MEMBERS"]]
    assert digest(original) == original_hash
    # Compare every untouched member's bytes, not just archive names.
    def member_hashes(path):
        with tempfile.TemporaryDirectory(dir=root) as work:
            subprocess.run([ar, "x", path], cwd=work, check=True)
            return {p.name: digest(p) for p in Path(work).iterdir() if p.is_file()}
    old, new = member_hashes(original), member_hashes(lib)
    assert {name: sha for name, sha in old.items() if name not in API["MEMBERS"]} == new
    driver = sdk / "bin/ps4-kit-cc"
    for mode in ("debug", "release"):
        env = dict(os.environ, PS4_KIT_MODE=mode)
        obj = root / (mode + ".o")
        elf = root / (mode + ".elf")
        subprocess.run([driver, "-c", SOURCE, "-o", obj], check=True, env=env)
        commands = subprocess.run([driver, obj, "-###", "-o", elf], check=True,
                                  env=env, capture_output=True, text=True)
        args = shlex.split(next(row for row in commands.stderr.splitlines()
                                if "ld.lld" in row and "-lc" in row))
        assert args.count("-lc") == 1
        args[args.index("-lc")] = str(lib)
        subprocess.run(args, check=True, env=env)
        dynamic = subprocess.check_output([f"llvm-readelf-{major}", "--dyn-syms", "-W", elf],
                                          text=True)
        undefined = {row.split()[-1] for row in dynamic.splitlines() if "UND" in row}
        assert API["SYMBOLS"] <= undefined, API["SYMBOLS"] - undefined
        assert not any(name.startswith("ksem_") for name in undefined)
        print(mode, "10 imports POSIX natifs ; exécution Orbis non réalisée", proof["archive_sha256"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk", type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="kit-semaphore-test-") as directory:
        root = Path(directory)
        host(root)
        if args.sdk:
            target(root, args.sdk.resolve(strict=True))
