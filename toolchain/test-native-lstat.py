#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Hôte : sémantique de l’alias ; avec --sdk : liaison Orbis D/R."""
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
API = runpy.run_path(str(HERE / "native-lstat.py"))
SOURCE = r"""
#include <sys/stat.h>
#include <errno.h>
#undef lstat64
extern int lstat64(const char *, struct stat *);
int main(int argc, char **argv)
{
    struct stat a, b;
    if (argc != 2) return 1;
    if (lstat(argv[1], &a) || lstat64(argv[1], &b)) return 2;
    if (!S_ISLNK(a.st_mode) || a.st_mode != b.st_mode || a.st_ino != b.st_ino) return 3;
    errno = 0;
    if (lstat64("/not-a-real-ps4-kit-test-path", &b) != -1 || errno != ENOENT) return 4;
    return 0;
}
"""


def host(root):
    source = root / "host.c"
    source.write_text(SOURCE)
    executable = root / "host"
    subprocess.run(["cc", "-D_POSIX_C_SOURCE=200809L", "-std=c11", "-Wall", "-Wextra",
                    "-Werror", str(source), str(HERE / "native-lstat64.c"), "-o", str(executable)],
                   check=True)
    file = root / "file"
    file.touch()
    link = root / "link"
    link.symlink_to(file)
    subprocess.run([executable, link], check=True)
    print("lstat64 : lien symbolique et ENOENT préservés sur hôte")


def target(root, sdk):
    major = (sdk / "llvm-version.txt").read_text().split(".")[0]
    candidate = root / "candidate"
    (candidate / "lib").mkdir(parents=True)
    for name in ("include", "libc-overlay"):
        (candidate / name).symlink_to(sdk / name, target_is_directory=True)
    for name in ("libc.a", "libkernel.so"):
        shutil.copyfile(sdk / "lib" / name, candidate / "lib" / name)
    archive = candidate / "lib/libc.a"
    result = API["apply"](candidate, major)
    ar = f"llvm-ar-{major}"
    def members(path):
        return subprocess.check_output([ar, "t", path], text=True).splitlines()
    original = sdk / "lib/libc.a"
    assert [n for n in members(original) if n != "lstat.lo"] == [
        n for n in members(archive) if n != "lstat64-native.o"]
    source = root / "target.c"
    source.write_text(SOURCE)
    for mode in ("debug", "release"):
        env = dict(os.environ, PS4_KIT_MODE=mode)
        obj = root / (mode + ".o")
        elf = root / (mode + ".elf")
        driver = sdk / "bin/ps4-kit-cc"
        subprocess.run([driver, "-c", source, "-o", obj], check=True, env=env)
        commands = subprocess.run([driver, obj, "-###", "-o", elf], check=True,
                                  env=env, capture_output=True, text=True)
        args = shlex.split(next(row for row in commands.stderr.splitlines()
                                if "ld.lld" in row and "-lc" in row))
        assert args.count("-lc") == 1
        args[args.index("-lc")] = str(archive)
        subprocess.run(args, check=True, env=env)
        dynamic = subprocess.check_output([f"llvm-readelf-{major}", "--dyn-syms", "-W", elf],
                                          text=True)
        symbols = subprocess.check_output([f"llvm-nm-{major}", elf], text=True)
        assert any("UND" in row and row.split()[-1:] == ["lstat"]
                   for row in dynamic.splitlines())
        assert any(row.split()[-2:] == ["W", "lstat64"] for row in symbols.splitlines())
        print(mode, "lstat importé, lstat64 faible, aucun test cible", result["archive_sha256"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk", type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="kit-lstat-test-") as directory:
        root = Path(directory)
        host(root)
        if args.sdk:
            target(root, args.sdk.resolve(strict=True))
