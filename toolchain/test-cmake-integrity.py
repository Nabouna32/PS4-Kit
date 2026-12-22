#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Compter les vérifications CMake dans une copie temporaire de qualification."""
import hashlib
import json
import os
from pathlib import Path
import runpy
import shlex
import shutil
import subprocess
import sys
import tempfile
import time

HERE = Path(__file__).resolve().parent
verifier = runpy.run_path(str(HERE / "verify-orbis-sdk.py"))


def exercise(root, source):
    data = verifier["verify"](source)
    sdk = root / "sdk"
    shutil.copytree(source, sdk, symlinks=True)
    toolchain = sdk / "cmake/ps4-kit.cmake"
    shutil.copyfile(HERE / "orbis-sdk-toolchain.cmake", toolchain)
    manifest = sdk / "sdk-manifest.json"
    data["files"] = verifier["inventory"](sdk)
    manifest.write_text(json.dumps(data))
    verifier["verify"](sdk)
    trace = root / "calls"
    python = root / "python3"
    python.write_text("#!/bin/sh\necho verify >>" + shlex.quote(str(trace))
                      + "\nexec " + shlex.quote(sys.executable) + ' "$@"\n')
    python.chmod(0o755)
    env = dict(os.environ, PATH=f"{root}:{os.environ['PATH']}", PS4_KIT_MODE="debug")
    (root / "CMakeLists.txt").write_text("""
cmake_minimum_required(VERSION 3.22)
project(kit_test C)
include(CheckCSourceCompiles)
foreach(i RANGE 1 5)
  check_c_source_compiles("int main(void){return ${i};}" OK_${i})
  if(NOT OK_${i})
    message(FATAL_ERROR "Echec du test C")
  endif()
endforeach()
add_executable(probe main.c)
""")
    (root / "main.c").write_text("int main(void) { return 0; }\n")
    build = root / "build"
    command = ["cmake", "-G", "Ninja", "-S", root, "-B", build,
               "-DCMAKE_BUILD_TYPE=Debug", f"-DCMAKE_TOOLCHAIN_FILE={toolchain}"]

    def configure(count, error=None):
        trace.write_text("")
        start = time.monotonic()
        result = subprocess.run(command, env=env, text=True, stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT)
        if (error is None and result.returncode) or (error and (not result.returncode or error not in result.stdout)):
            raise ValueError(result.stdout)
        calls = len(trace.read_text().splitlines())
        if calls != count:
            raise ValueError(f"{calls} vérifications au lieu de {count}")
        print(f"{calls} vérification(s), {time.monotonic()-start:.2f} s, {error or 'OK'}")

    configure(1)
    subprocess.run(["cmake", "--build", build], env=env, check=True)
    configure(1)
    if "PS4_KIT_CHECKED_ID" in (build / "CMakeCache.txt").read_text():
        raise ValueError("Preuve persistante")
    header = sdk / "include/ps4-kit/diagnostics.h"
    original = header.read_bytes()
    header.write_bytes(original + b"\n")
    configure(1, "integrity check failed")
    header.write_bytes(original)
    command.append("-DPS4_KIT_EXPECTED_MANIFEST_SHA256=" + hashlib.sha256(manifest.read_bytes()).hexdigest())
    manifest.write_bytes(manifest.read_bytes() + b"\n")
    configure(0, "manifest does not match")
    manifest.rename(root / "redirect")
    manifest.symlink_to(root / "redirect")
    configure(0, "manifest redirected")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        exercise(Path(tmp).resolve(), Path(sys.argv[1]).resolve(strict=True))
