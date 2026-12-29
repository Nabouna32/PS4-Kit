#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Namespace private p11-kit static symbols while keeping its upstream public ABI."""
import pathlib
import re
import subprocess
import sys
import tempfile

from pathlib import Path
LLVM_MAJOR = dict(line.split("=", 1) for line in (Path(__file__).resolve().parents[1] / "toolchain/orbis-runtime.lock").read_text().splitlines() if line)["LLVM_VERSION"].split(".")[0]

def defined(archive):
    result = subprocess.check_output(
        [f"llvm-nm-{LLVM_MAJOR}", "--defined-only", "--extern-only", "--format=posix", str(archive)],
        text=True,
    )
    symbols = {}
    for line in result.splitlines():
        if not line.strip() or line.endswith(":"):
            continue
        name, kind, *_ = line.split()
        if not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", name) or kind not in "BDRTVW":
            raise ValueError(f"unrecognized external symbol: {line}")
        symbols.setdefault(name, []).append(kind)
    if any(sum(k not in "VW" for k in kinds) > 1 for kinds in symbols.values()):
        raise ValueError("multiple strong definitions")
    return symbols

def namespace(archive, version_map, output):
    if output.exists():
        raise ValueError("namespace output already exists")
    public = set(re.findall(r"^\s+([A-Za-z_][A-Za-z0-9_]*);$", version_map.read_text(), re.M))
    if not public or "p11_kit_modules_load" not in public or "C_GetFunctionList" not in public:
        raise ValueError("unexpected upstream version map")
    before = defined(archive)
    if public - before.keys():
        raise ValueError("upstream public symbols missing")
    prefix = "ps4kit_p11_internal_"
    private = before.keys() - public
    if not private or any(name.startswith(prefix) for name in before):
        raise ValueError("unexpected private namespace")
    mapping = {name: prefix + name for name in private}
    with tempfile.TemporaryDirectory() as tmp:
        path = pathlib.Path(tmp) / "symbols"
        path.write_text("".join(f"{key} {mapping[key]}\n" for key in sorted(mapping)))
        subprocess.run([f"llvm-objcopy-{LLVM_MAJOR}", "--redefine-syms", str(path), str(archive), str(output)], check=True)
    subprocess.run([f"llvm-ranlib-{LLVM_MAJOR}", str(output)], check=True)
    after = defined(output)
    expected = {mapping.get(key, key): kinds for key, kinds in before.items()}
    if expected != after:
        raise ValueError("namespace unexpectedly changed external symbol types")
    print(f"p11-kit: {len(public)} public symbols, {len(private)} private renamed")

if __name__ == "__main__":
    if len(sys.argv) != 4:
        sys.exit("Usage: namespace-p11kit-static.py ARCHIVE VERSION_MAP OUTPUT")
    try:
        namespace(*(pathlib.Path(x) for x in sys.argv[1:]))
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        sys.exit(str(error))
