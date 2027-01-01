#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""En-têtes autonomes : aucun lien, appel NP, compte, réseau ou test matériel."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import runpy
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
EXPORT = runpy.run_path(str(HERE / "export-sdk.py"))
ADAPT = EXPORT["adapt_orbis_header"]
REGISTRY = json.loads((HERE / "orbis-includes.json").read_text())
PREFIXES = {
    "NpCommon.h": b"#include <stddef.h>\n",
    "_types/Np.h": b"#include <stddef.h>\n#include <stdint.h>\n#include <stdbool.h>\n",
    "_types/rtc.h": b"#pragma once\n#include <stdint.h>\n",
}
HEADERS = ("NpCommon.h", "NpManager.h", "NpTrophy.h", "_types/Np.h", "_types/rtc.h")


def digest(raw):
    return hashlib.sha256(raw).hexdigest()


def rejects(raw, name, patch):
    try:
        ADAPT(raw, name, patch)
    except ValueError as exc:
        assert name in str(exc), exc
    else:
        raise AssertionError(name)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk", type=Path)
    args = parser.parse_args()
    coverage = (HERE.parent / "docs/evidence/openorbis-0.5.4.tsv").read_text().splitlines()
    for name, prefix in PREFIXES.items():
        raw = b"/* declarations intact */\r\n"
        patch = dict(REGISTRY[name], sha256=digest(raw))
        assert ADAPT(raw, name, patch) == prefix + raw
        rejects(raw + b"changed", name, patch)
        rejects(prefix + raw, name, patch)
        path = "include/orbis/" + name
        assert coverage.count(f"différent\t{path}\t{path}") == 1
    for name, patch in REGISTRY.items():
        if name in PREFIXES:
            continue
        untouched = b"/* existing header */"
        raw = b"".join((line + "\n").encode() for line in patch.get("remove_lines", ())) + untouched
        expected = ("#pragma once\n" if patch.get("pragma_once", False) else "")
        expected += "".join(f"#include <{item}>\n" for item in patch["includes"])
        assert ADAPT(raw, name, dict(patch, sha256=digest(raw))) == expected.encode() + untouched
    print("3 préfixes, 6 refus, préfixes historiques et couverture export : PASS")
    if args.sdk is None:
        return

    sdk = args.sdk.resolve(strict=True)
    with tempfile.TemporaryDirectory(prefix="np-rtc-headers-") as temporary:
        root = Path(temporary)
        original = root / "original"
        candidate = root / "candidate"
        for name in HEADERS:
            raw = (sdk / "include/orbis" / name).read_bytes()
            if name in PREFIXES:
                prefix = PREFIXES[name]
                patch = REGISTRY[name]
                # Accept either original or already exported exact header.
                if raw.startswith(prefix) and digest(raw[len(prefix):]) == patch["sha256"]:
                    raw = raw[len(prefix):]
                corrected = ADAPT(raw, name, patch)
                assert corrected == prefix + raw
            else:
                corrected = raw
            for directory, content in ((original, raw), (candidate, corrected)):
                dest = directory / "orbis" / name
                dest.parent.mkdir(parents=True, exist_ok=True)
                dest.write_bytes(content)

        major = EXPORT["LLVM_MAJOR"]
        count = 0
        for mode in ("host", "debug", "release"):
            env = dict(os.environ)
            if mode == "host":
                env.pop("PS4_KIT_MODE", None)
                cc, cxx = "clang-" + major, "clang++-" + major
            else:
                env["PS4_KIT_MODE"] = mode
                cc, cxx = sdk / "bin/ps4-kit-cc", sdk / "bin/ps4-kit-c++"
            for driver, suffix, std in ((cc, "c", "c17"), (cxx, "cpp", "c++20")):
                src = root / ("probe." + suffix)
                base = [driver, "-std=" + std, "-fsyntax-only"]
                for name in HEADERS:
                    src.write_text(f"#include <orbis/{name}>\n#include <orbis/{name}>\n")
                    failed = subprocess.run([*base, "-I" + str(original), src], env=env,
                                            capture_output=True, text=True)
                    assert failed.returncode != 0 and any(
                        missing in failed.stderr for missing in ("size_t", "bool", "uint64_t")
                    ), (mode, suffix, name, failed.stderr)
                    subprocess.run([*base, "-I" + str(candidate), src], env=env, check=True)
                    count += 1
                for order in (HEADERS, tuple(reversed(HEADERS))):
                    src.write_text("".join(f"#include <orbis/{name}>\n" for name in order))
                    subprocess.run([*base, "-I" + str(candidate), src], env=env, check=True)
                    count += 1
            print(mode, "C/C++ : 10 inclusions autonomes/doubles et 4 combinaisons PASS")
        print(count, "compilations sans lien ni appel")

if __name__ == "__main__":
    main()
