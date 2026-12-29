#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Vérifier la liaison individuelle des interfaces Orbis sans les exécuter."""
import argparse
import collections
import concurrent.futures
import csv
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

LLVM_MAJOR = dict(line.split("=", 1) for line in (Path(__file__).resolve().parents[1] / "toolchain/orbis-runtime.lock").read_text().splitlines() if line)["LLVM_VERSION"].split(".")[0]

ROOT = Path(__file__).resolve().parents[1]


def run(*args, env=None):
    process = subprocess.run(args, text=True, capture_output=True, env=env, timeout=60)
    if process.returncode:
        raise RuntimeError(process.stderr.strip() or str(args[0]))
    return process.stdout


def symbols(sdk):
    with (ROOT / "docs/evidence/openorbis-0.5.4.tsv").open(encoding="utf-8") as f:
        names = {path[4:] for _, path, target in csv.reader(f, delimiter="\t")
                 if path.startswith("lib/") and path.endswith(".so") and path == target}
    actual = {p.name for p in (sdk / "lib").glob("*.so")}
    if len(names) != 422 or names != actual:
        raise ValueError(f"Inventaire inattendu : {len(actual)} interfaces, {sorted(names ^ actual)}")
    output = run(f"llvm-nm-{LLVM_MAJOR}", "--dynamic", "--defined-only", "-A", "--format=posix",
                 *(sdk / "lib" / n for n in sorted(names)))
    exports = {name: [] for name in sorted(names)}
    for line in output.splitlines():
        source, entry = line.split(": ", 1)
        symbol, kind, *_ = entry.split()
        if kind == "T" and symbol not in {"initLibrary", "cleanUpLibrary"}:
            if not re.fullmatch(r"[a-zA-Z_][a-zA-Z_0-9]*", symbol):
                raise ValueError(f"Nom de symbole inattendu : {symbol}")
            exports[Path(source).name].append(symbol)
    freq = collections.Counter(s for group in exports.values() for s in group)
    for name, group in exports.items():
        if not group:
            raise ValueError(f"Aucun symbole contrôlable dans {name}")
        group.sort(key=lambda s: (freq[s], not s.startswith("sce"), s.startswith("_"), s))
    return exports


def probe(sdk, mode, name, symbol):
    env = {k: os.environ[k] for k in ("PATH", "HOME")}
    env["PS4_KIT_MODE"] = mode
    env["OO_PS4_TOOLCHAIN"] = str(sdk)
    with tempfile.TemporaryDirectory() as temp:
        src = Path(temp) / "probe.c"
        elf = Path(temp) / "probe.elf"
        # Référence de liaison uniquement. Aucune hypothèse sur les arguments.
        src.write_text(f'extern void imported(void) __asm__("{symbol}");\n'
                       'void (*volatile address)(void) = imported;\n'
                       'int main(void) { return address == 0; }\n')
        trace = run(sdk / "bin/ps4-kit-cc", src, "-Wl,--trace", "-l:" + name, "-o", elf, env=env)
        if str(sdk / "lib" / name) not in trace.splitlines():
            raise ValueError("Origine de la bibliothèque non vérifiée")
        output = run("readelf", "-W", "-d", "--dyn-syms", elf)
        if not any("(NEEDED)" in line and f"[{name}]" in line for line in output.splitlines()):
            raise ValueError("Dépendance dynamique absente")
        if not re.search(r"\bUND\s+" + re.escape(symbol) + r"$", output, re.M):
            raise ValueError("Import dynamique absent")
        orbis = Path(temp) / "probe.oelf"
        boot = Path(temp) / "eboot.bin"
        run("create-fself", f"-in={elf}", f"-out={orbis}", "--eboot", boot,
            "--paid", "0x3800000000000055", env=env)
        if not boot.is_file() or not boot.stat().st_size:
            raise ValueError("Binaire PS4 absent")
        if name[:-3].encode() not in orbis.read_bytes().split(b"\0"):
            raise ValueError("Bibliothèque absente après conversion Orbis")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    parser.add_argument("--jobs", type=int, default=4, choices=range(1, 17))
    args = parser.parse_args()
    sdk = args.sdk.resolve(strict=True)
    run(sdk / "bin/ps4-kit-cc", "--verify-sdk")
    exports = symbols(sdk)
    tasks = [(mode, name, group[0]) for name, group in exports.items()
             for mode in ("debug", "release")]
    errors = 0
    print("mode\tbibliothèque\tsymbole\tliaison et conversion", flush=True)
    with concurrent.futures.ThreadPoolExecutor(args.jobs) as executor:
        futures = {executor.submit(probe, sdk, *task): task for task in tasks}
        for future, task in futures.items():
            try:
                future.result()
                status = "OK"
            except (OSError, RuntimeError, ValueError, subprocess.TimeoutExpired) as exc:
                errors += 1
                status = "ÉCHEC"
                print(*task, exc, file=sys.stderr)
            print(*task, status, sep="\t", flush=True)
    print(f"{len(tasks) - errors}/{len(tasks)} liaisons et conversions vérifiées", file=sys.stderr)
    return int(errors != 0)


if __name__ == "__main__":
    sys.exit(main())
