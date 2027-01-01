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


def verify_sdk(sdk):
    manifest = json.loads((sdk / "sdk-manifest.json").read_text())
    environment = AUDIT["compiler_environment"](manifest, os.environ, Path.home())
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
        for mode in ("debug", "release"):
            count = failures = 0
            env = dict(environment, PS4_KIT_MODE=mode)
            for lang, driver, std in (("c", "ps4-kit-cc", "c17"),
                                      ("c++", "ps4-kit-c++", "c++20")):
                args = [sdk / "bin" / driver, "-std=" + std, "-fsyntax-only", "-x", lang, "-"]
                for name in HEADERS:
                    code = f"#include <orbis/{name}>\n#include <orbis/{name}>\n"
                    before = subprocess.run([*args[:-1], "-I" + str(original), "-"],
                                            input=code, env=env, capture_output=True, text=True, timeout=30)
                    expected_failure = lang == "c" or name not in C_ONLY_FAILURES
                    assert bool(before.returncode) == expected_failure, (mode, lang, name, before.stderr)
                    if expected_failure:
                        assert any(t in before.stderr for t in
                                   ("size_t", "bool", "uint32_t", "int32_t", "wchar_t", "OrbisAppInfo")), before.stderr
                        failures += 1
                    subprocess.run([*args[:-1], "-I" + str(candidate), "-"], input=code,
                                   env=env, text=True, check=True, timeout=30)
                    count += 1
            print(f"{mode}: {failures} original failures reproduced, {count} corrected C/C++ double includes PASS")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk", type=Path)
    args = parser.parse_args()
    verify_registry()
    if args.sdk is not None:
        verify_sdk(args.sdk.resolve(strict=True))
