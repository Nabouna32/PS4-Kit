#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Qualify self-contained Orbis headers without linking or executing target code."""
import argparse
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
ADAPT = runpy.run_path(str(HERE / "export-sdk.py"))["adapt_orbis_header"]
AUDIT = runpy.run_path(str(HERE / "audit-capabilities.py"))
REGISTRY = json.loads((HERE / "orbis-includes.json").read_text())
INCLUDES = {
    "AppInstUtil.h": ["stdbool.h"],
    "_types/bgft.h": ["stddef.h", "stdint.h"],
    "Pigletv2VSH.h": ["stdint.h", "stdbool.h"],
    "RegMgr.h": ["stddef.h"],
    "_types/common_dialog.h": ["stddef.h"],
    "_types/http.h": ["stdint.h"],
    "_types/ime_dialog.h": ["stddef.h"],
    "_types/net.h": ["stdint.h", "stddef.h"],
    "SysCore.h": ["orbis/_types/kernel.h"],
}
HEADERS = (*INCLUDES, "Bgft.h", "_types/msg_dialog.h")
C_ONLY_FAILURES = {"AppInstUtil.h", "_types/ime_dialog.h"}
BUILTIN_HEADERS = ("libc.h", "LibcInternal.h")
BUILTIN_LINES = tuple(f"void __sync_fetch_and_{op}_16();" for op in
                      ("add", "and", "or", "sub", "xor")) + ("void __sync_lock_test_and_set_16();",)


def digest(raw):
    return hashlib.sha256(raw).hexdigest()


def prefix(name):
    return "".join(f"#include <{item}>\n" for item in INCLUDES[name]).encode("ascii")


def reject(raw, name, patch):
    try:
        ADAPT(raw, name, patch)
    except ValueError as exc:
        assert name in str(exc), exc
    else:
        raise AssertionError(f"Unverified input accepted: {name}")


def verify_registry():
    coverage = (HERE.parent / "docs/evidence/openorbis-0.5.4.tsv").read_text().splitlines()
    for name in INCLUDES:
        assert REGISTRY[name]["includes"] == INCLUDES[name], name
        raw = b"/* existing header */\r\n"
        patch = dict(REGISTRY[name], sha256=digest(raw))
        assert ADAPT(raw, name, patch) == prefix(name) + raw
        reject(raw + b"changed", name, patch)
        reject(prefix(name) + raw, name, patch)
        path = "include/orbis/" + name
        assert coverage.count(f"différent\t{path}\t{path}") == 1, name
    print("9 exact prefixes, 18 modified/double-prefixed input refusals, coverage: PASS")
    for name in BUILTIN_HEADERS:
        assert REGISTRY[name]["remove_lines"] == list(BUILTIN_LINES)
        raw = b"/* existing header */\r\n" + b"".join((line + "\n").encode() for line in BUILTIN_LINES) + b"void unrelated();\n"
        patch = dict(REGISTRY[name], sha256=digest(raw))
        expected = b"/* existing header */\r\nvoid unrelated();\n"
        assert ADAPT(raw, name, patch) == expected
        reject(raw + b"changed", name, patch)
        reject(expected, name, patch)
        for altered in (raw.replace((BUILTIN_LINES[0] + "\n").encode(), b""), raw + (BUILTIN_LINES[0] + "\n").encode()):
            reject(altered, name, dict(patch, sha256=digest(altered)))
        path = "include/orbis/" + name
        assert coverage.count(f"différent\t{path}\t{path}") == 1
    print("2 exact builtin declaration removals, 8 modified/missing/duplicate input refusals, coverage: PASS")


def verify_sdk(sdk, archive):
    manifest = json.loads((sdk / "sdk-manifest.json").read_text())
    environment = AUDIT["compiler_environment"](manifest, os.environ, Path.home())
    with tarfile.open(archive) as source:
        archive_headers = {name: source.extractfile("OpenOrbis/PS4Toolchain/include/orbis/" + name).read()
                           for name in BUILTIN_HEADERS}
        archive_library = source.extractfile("OpenOrbis/PS4Toolchain/lib/libSceLibcInternal.so").read()
    library = sdk / "lib/libSceLibcInternal.so"
    assert library.read_bytes() == archive_library
    symbols = subprocess.check_output(["llvm-nm", "-D", library], env=environment, text=True)
    names = {line.split()[-1] for line in symbols.splitlines() if line.strip()}
    assert all(line.removeprefix("void ").removesuffix("();") in names for line in BUILTIN_LINES)
    print("LibcInternal import library unchanged; six builtin symbols still present")
    with tempfile.TemporaryDirectory(prefix="orbis-includes-") as work:
        root = Path(work)
        original, candidate = root / "original", root / "candidate"
        # Preserve relative imports, including dependencies outside this lot.
        for directory in (original, candidate):
            shutil.copytree(sdk / "include/orbis", directory / "orbis")
        for name in INCLUDES:
            raw = (sdk / "include/orbis" / name).read_bytes()
            pfx = prefix(name)
            patch = REGISTRY[name]
            if raw.startswith(pfx) and digest(raw[len(pfx):]) == patch["sha256"]:
                raw = raw[len(pfx):]
            corrected = ADAPT(raw, name, patch)
            assert corrected == pfx + raw
            (original / "orbis" / name).write_bytes(raw)
            (candidate / "orbis" / name).write_bytes(corrected)
        for name in BUILTIN_HEADERS:
            raw = archive_headers[name]
            corrected = ADAPT(raw, name, REGISTRY[name])
            assert (sdk / "include/orbis" / name).read_bytes() in (raw, corrected)
            removed = {(line + "\n").encode() for line in BUILTIN_LINES}
            assert corrected == b"".join(line for line in raw.splitlines(keepends=True)
                                        if line not in removed)
            (original / "orbis" / name).write_bytes(raw)
            (candidate / "orbis" / name).write_bytes(corrected)
        for mode in ("debug", "release"):
            count = failures = warnings = 0
            env = dict(environment, PS4_KIT_MODE=mode)
            for lang, driver, std in (("c", "ps4-kit-cc", "c17"),
                                      ("c++", "ps4-kit-c++", "c++20")):
                args = [sdk / "bin" / driver, "-std=" + std, "-fsyntax-only", "-x", lang, "-"]
                for name in (*HEADERS, *BUILTIN_HEADERS):
                    code = f"#include <orbis/{name}>\n#include <orbis/{name}>\n"
                    before = subprocess.run([*args[:-1], "-I" + str(original), "-"],
                                            input=code, env=env, capture_output=True, text=True, timeout=30)
                    expected_failure = lang == "c" or name not in C_ONLY_FAILURES
                    assert bool(before.returncode) == expected_failure, (mode, lang, name, before.stderr)
                    if expected_failure:
                        assert any(t in before.stderr for t in
                                   ("size_t", "bool", "uint32_t", "int32_t", "wchar_t", "OrbisAppInfo", "__sync_")), before.stderr
                        failures += 1
                    after = subprocess.run([*args[:-1], "-I" + str(candidate), "-"], input=code,
                                           env=env, text=True, capture_output=True, timeout=30)
                    assert after.returncode == 0, (mode, lang, name, after.stderr)
                    warnings += sum("warning:" in line for line in after.stderr.splitlines())
                    count += 1
            print(f"{mode}: {failures} original failures reproduced, {count} corrected C/C++ double includes PASS; {warnings} warnings remain in inherited declarations")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk", type=Path)
    parser.add_argument("--archive", type=Path, default=Path.home() / "dev/archives/openorbis-0.5.4-toolchain-llvm-18.tar.gz")
    args = parser.parse_args()
    verify_registry()
    if args.sdk is not None:
        verify_sdk(args.sdk.resolve(strict=True), args.archive)
