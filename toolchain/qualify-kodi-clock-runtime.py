#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Verify the libc++ clock correction and static Orbis unwind tables."""
import argparse
import contextlib
import sys
import hashlib
import importlib.util
import json
from pathlib import Path
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("prepare", HERE / "prepare-kodi-runtime.py")
prepare = importlib.util.module_from_spec(spec)
spec.loader.exec_module(prepare)
EXPECTED = {"chrono.cpp.o", "operations.cpp.o"}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def run(*args):
    return subprocess.check_output(args, timeout=60)


def compare(old, new):
    # Both inputs must derive from the same immutable sources and headers.
    with contextlib.redirect_stdout(sys.stderr):
        prepare.verify(old)
        prepare.verify(new)
    require((old / "prepared.json").read_bytes() == (new / "prepared.json").read_bytes(),
            "Runtime prepared sources differ")
    cache = (new / "build/libcxx/CMakeCache.txt").read_text().splitlines()
    require(any(x.startswith("LIBCXX_HAS_RT_LIB:") and x.endswith("=OFF") for x in cache),
            "Corrected target librt contract not selected")
    require("LIBUNWIND_IS_BAREMETAL:BOOL=ON" in cache,
            "Orbis static unwind mode missing")
    run(sys.executable, "-B", str(HERE / "test-orbis-unwind.py"),
        str(new / "sysroot/lib/libunwind.a"))
    lock = json.loads((HERE / "kodi-sdk-headers.lock.json").read_text())
    for name, sha in lock["independent_runtime_header_trees_sha256"].items():
        require(prepare.tree_digest(old / "sysroot" / name) ==
                prepare.tree_digest(new / "sysroot" / name) == sha,
                f"Header tree changed: {name}")
    historic = json.loads((HERE.parent / "docs/evidence/kodi-runtime-link.json").read_text())
    old_archives = historic["qualification"]["runtime"]["archives"]
    changes = {}
    unwind_changes = {}
    archives = {}
    for name, identity in old_archives.items():
        a = old / "sysroot/lib" / name
        b = new / "sysroot/lib" / name
        require(prepare.digest(a) == identity["sha256"], f"Wrong previous archive: {name}")
        members = run("llvm-ar-22", "t", str(a)).decode().splitlines()
        require(members == run("llvm-ar-22", "t", str(b)).decode().splitlines()
                and len(set(members)) == len(members), f"Archive members changed: {name}")
        archives[name] = dict(identity, sha256=prepare.digest(b), bytes=b.stat().st_size)
        for member in members:
            before = run("llvm-ar-22", "p", str(a), member)
            after = run("llvm-ar-22", "p", str(b), member)
            if before == after:
                continue
            if name == "libunwind.a":
                unwind_changes[member] = {"previous_sha256": digest(before),
                                          "rebuilt_sha256": digest(after)}
                continue
            require(name == "libc++.a" and member in EXPECTED,
                    f"Unexpected changed object: {name}/{member}")
            with tempfile.TemporaryDirectory(prefix="kit-clock-compare-") as directory:
                temp = Path(directory)
                source = temp / "old.o"
                source.write_bytes(before)
                section = temp / "deplibs"
                normalized = temp / "normalized.o"
                # Compare the real source rebuild, not a postprocessed output.
                run("llvm-objcopy-22", "--dump-section=.deplibs=" + str(section),
                    str(source), str(temp / "inspect.o"))
                require(section.read_bytes() == b"rt\0", f"Unexpected autolink: {member}")
                run("llvm-objcopy-22", "--remove-section=.deplibs", str(source), str(normalized))
                require(normalized.read_bytes() == after,
                        f"Non-metadata changes in {member}")
            changes[member] = {"previous_sha256": digest(before),
                               "rebuilt_sha256": digest(after),
                               "only_removed_section": ".deplibs:rt"}
    require(set(changes) == EXPECTED, "Missing expected corrected objects")
    require(set(unwind_changes) == {"libunwind.cpp.o"}, "Unexpected unwind object changes")
    return {"schema_version": 2, "unwind_members": unwind_changes,
            "prepared_runtime": json.loads((new / "prepared.json").read_text()),
            "previous_runtime_proof_sha256": prepare.digest(HERE.parent / "docs/evidence/kodi-runtime-link.json"),
            "previous_archives": old_archives,
            "archives": archives, "changed_members": changes,
            "header_trees_sha256": lock["independent_runtime_header_trees_sha256"],
            "build_recipe_sha256": prepare.digest(HERE / "build-kodi-runtime.sh"),
            "hardware_execution": "NOT_PERFORMED"}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--previous", required=True, type=Path)
    parser.add_argument("--corrected", required=True, type=Path)
    args = parser.parse_args()
    try:
        print(json.dumps(compare(args.previous.resolve(), args.corrected.resolve()), indent=2) + "\n", end="")
    except (OSError, KeyError, ValueError, subprocess.SubprocessError) as error:
        parser.exit(1, f"Clock runtime qualification failed: {error}\n")
