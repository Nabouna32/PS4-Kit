#!/usr/bin/env python3
"""Exercise actual patched CPython host objects without rebuilding the bootstrap."""
import argparse
import hashlib
from pathlib import Path
import shlex
import subprocess
import tarfile
import tempfile

KIT = Path(__file__).resolve().parents[1]
SOURCE_SHA256 = "f5ef0f2eee3292c1f4bc08318f5325fa1fbb050d1f1182ec44f261492281a1c4"
FILES = ("Python/fileutils.c", "Modules/_io/fileio.c", "Modules/socketmodule.c")


def run(argv, **kwargs):
    return subprocess.run(argv, check=True, **kwargs)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("bootstrap", type=Path)
    parser.add_argument("archive", type=Path)
    args = parser.parse_args()
    root = args.bootstrap.resolve(strict=True)
    source = root / "Python-3.14.11"
    build = root / "build"
    with args.archive.open("rb") as stream:
        if hashlib.file_digest(stream, "sha256").hexdigest() != SOURCE_SHA256:
            raise ValueError("Archive source différente")
    version = subprocess.check_output(
        [str(build / "python"), "-I", "-B", "-c",
         "import sys; print(sys.version.split()[0])"], text=True).strip()
    if version != "3.14.11":
        raise ValueError("Interpréteur bootstrap différent")
    with tempfile.TemporaryDirectory(prefix="kit-cpython-fd-") as directory:
        tmp = Path(directory)
        with tarfile.open(args.archive) as tar:
            for name in FILES:
                payload = tar.extractfile("Python-3.14.11/" + name).read()
                if (source / name).read_bytes() != payload:
                    raise ValueError("Source bootstrap modifiée : " + name)
                path = tmp / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(payload)
        (tmp / "Include").mkdir()
        for patch in ("cpython-3.14.11-fd-check.patch", "cpython-3.14.11-orbis-fd-policy.patch"):
            run(["patch", "--fuzz=0", "-p1", "-i", str(KIT/"toolchain"/patch)], cwd=tmp)
        objects = []
        compiler = None
        for name in FILES:
            target = str(Path(name).with_suffix(".o"))
            original = str(source / name)
            dry = subprocess.check_output(["make", "-n", "-W", original, target], cwd=build, text=True)
            commands = [shlex.split(line) for line in dry.splitlines()
                        if original in line and " -c " in line]
            if len(commands) != 1:
                raise ValueError("Commande de compilation ambiguë : " + name)
            cmd = commands[0]
            compiler = cmd[0]
            if cmd.count("-o") != 1 or cmd.count(original) != 1:
                raise ValueError("Commande de compilation inattendue")
            output = tmp / Path(target).name
            cmd[cmd.index("-o") + 1] = str(output)
            cmd[cmd.index(original)] = str(tmp / name)
            cmd.extend(["-DPS4KIT_CPYTHON_FD_CHECK", "-I"+str(KIT/"runtime"),
                        "-I"+str(tmp/"Include"), "-I"+str((source/name).parent)])
            run(cmd, cwd=build)
            objects.append(str(output))
        binary = tmp / "policy-probe"
        run([compiler, "-std=c17", "-D_GNU_SOURCE", "-Wall", "-Wextra", "-Werror",
             "-I"+str(build), "-I"+str(source/"Include"), "-I"+str(tmp/"Include"),
             "-I"+str(KIT/"runtime"), str(KIT/"toolchain/test-cpython-policy-host.c"),
             *objects, str(build/"libpython3.14.a"), "-Wl,--wrap=fcntl64",
             "-Wl,--export-dynamic", "-ldl", "-lm", "-pthread", "-o", str(binary)])
        fixture = tmp / "fixture"
        fixture.write_bytes(b"policy-fixture")
        modules = build / (build/"pybuilddir.txt").read_text().strip()
        run([str(binary), str(source/"Lib"), str(modules), str(fixture)], timeout=40)
        print("CPython bootstrap unchanged; three patched host objects exercised")


if __name__ == "__main__":
    main()
