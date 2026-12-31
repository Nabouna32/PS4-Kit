#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Relier les consommateurs existants avec le seul cœur runtime candidat.

Aucun changement du SDK actif, aucun PKG, aucune exécution cible.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import runpy
import shlex
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
TOOLS = ROOT / "toolchain"
P = runpy.run_path(str(ROOT / "scripts/promote-provider.py"))
VERIFY = runpy.run_path(str(TOOLS / "verify-orbis-sdk.py"))


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def package(sdk, mode, family, stem, expected=None):
    prefix = sdk.parent / ("ps4-kit-" + family) / "active" / mode
    manifest = f"share/{stem}-artifacts.sha256"
    identity = digest(prefix / manifest)
    if expected is not None and identity != expected:
        raise ValueError(f"Manifeste {family}/{mode} différent")
    P["verified_inventory"](prefix, {manifest: identity})
    return prefix, identity


def versioned(sdk, mode, family):
    lock = json.loads((TOOLS / (family + "-active.lock.json")).read_text())
    return package(sdk, mode, family, family, lock["profiles"][mode])


def symbols(nm, file, defined):
    output = subprocess.check_output([nm, "--format=posix", "--extern-only",
                                      "--defined-only" if defined else "--undefined-only", file],
                                     text=True)
    return {tuple(line.split()[:2]) for line in output.splitlines() if line.strip()}


def link(sdk, runtime, mode, source, pkg, roots, expected_archives, output, family, nm, env):
    pcenv = dict(env, PKG_CONFIG_LIBDIR=os.pathsep.join(str(p / "lib/pkgconfig") for p in (*roots, sdk)))
    pcenv.pop("PKG_CONFIG_PATH", None)
    pcenv.pop("PKG_CONFIG_SYSROOT_DIR", None)
    packages = pkg.split()
    for name in packages:
        selected_pc = Path(subprocess.check_output(["pkg-config", "--path", name], env=pcenv, text=True).strip())
        if selected_pc.resolve() != roots[0] / "lib/pkgconfig" / (name + ".pc"):
            raise ValueError(f"Métadonnée {name} différente")
    flags = shlex.split(subprocess.check_output(["pkg-config", "--static", "--cflags", *packages],
                                                env=pcenv, text=True))
    libs = shlex.split(subprocess.check_output(["pkg-config", "--static", "--libs", *packages],
                                               env=pcenv, text=True))
    cxx = source.suffix == ".cpp"
    driver = sdk / "bin" / ("ps4-kit-c++" if cxx else "ps4-kit-cc")
    obj = output.with_suffix(".o")
    subprocess.run([driver, "-std=c++20" if cxx else "-std=c17", "-UNDEBUG",
                    *flags, "-c", source, "-o", obj], check=True, env=env)
    preview = subprocess.check_output([driver, obj, "-Wl,-t", *libs, "-o", output, "-###"],
                                      text=True, stderr=subprocess.STDOUT, env=env)
    lines = [shlex.split(line) for line in preview.splitlines() if line.lstrip().startswith('"')]
    rows = [line for line in lines if line and Path(line[0]).name.startswith("ld.lld-")]
    if len(rows) != 1:
        raise ValueError("Commande de liaison Orbis non identifiable")
    command = rows[0]
    relative = Path("lib") / ("release" if mode == "release" else "") / "kit-core.o"
    old = str(sdk / relative)
    new = str(runtime / relative)
    if command.count(old) != 1 or new in command:
        raise ValueError("Substitution du seul cœur runtime ambiguë")
    command[command.index(old)] = new
    result = subprocess.run(command, env=env, text=True, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, check=False)
    if result.returncode:
        raise RuntimeError(result.stdout[-8000:])
    if new not in result.stdout or old in result.stdout:
        raise ValueError("Le cœur runtime candidat n'a pas été sélectionné seul")
    trace = result.stdout.splitlines()
    for archive in expected_archives:
        selected = [Path(line.split("(", 1)[0].strip()).resolve()
                    for line in trace if "/" + archive.name in line and
                    line.split("(", 1)[0].strip().endswith("/" + archive.name)]
        if not selected or any(p != archive for p in selected):
            raise ValueError(f"Archive concurrente ou absente : {archive}")
    subprocess.run(["python3", "-B", TOOLS / "check-oelf-dynamic.py", output], check=True, env=env)
    exported = symbols(nm, output, True)
    if ("getrandom", "W") not in exported or ("getentropy", "T") not in exported:
        raise ValueError("Symboles d'entropie inadéquats")
    print(json.dumps({"mode":mode, "consumer":family, "elf_bytes":output.stat().st_size,
                      "elf_sha256":digest(output), "runtime_sha256":digest(runtime / relative),
                      "archives": {p.name:digest(p) for p in expected_archives}}), flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk", type=Path, required=True)
    parser.add_argument("--runtime", type=Path, required=True)
    args = parser.parse_args()
    sdk, runtime = args.sdk.absolute(), args.runtime.absolute()
    if sdk.resolve() != sdk or runtime.resolve() != runtime or runtime.is_relative_to(sdk):
        parser.error("Chemins SDK/runtime non canoniques ou confondus")
    verified = VERIFY["verify"](sdk)
    if ((runtime / "link.x").read_bytes() != (sdk / "link.x").read_bytes() or
            (runtime / "link-wraps.txt").read_bytes() != (sdk / "link-wraps.txt").read_bytes()):
        parser.error("Script de liaison ou wrappers modifiés")
    llvm = (sdk / "llvm-version.txt").read_text().strip().split(".")[0]
    nm = f"llvm-nm-{llvm}"
    with tempfile.TemporaryDirectory(prefix="entropy-consumers-") as directory:
        work = Path(directory)
        python = work / "python.c"
        python.write_text("#include <Python.h>\nint main(void){Py_Initialize(); return Py_FinalizeEx()!=0;}\n")
        for mode in ("debug", "release"):
            env = dict(os.environ, PS4_KIT_MODE=mode)
            relative = Path("lib") / ("release" if mode == "release" else "") / "kit-core.o"
            original, candidate = sdk / relative, runtime / relative
            old, new = symbols(nm, original, True), symbols(nm, candidate, True)
            if old != new:
                raise ValueError("ABI nominale du cœur runtime modifiée")
            added = symbols(nm, candidate, False) - symbols(nm, original, False)
            removed = symbols(nm, original, False) - symbols(nm, candidate, False)
            if added != {("fstat", "U")} or removed:
                raise ValueError(f"Imports nouveaux ou supprimés inattendus : {added}, {removed}")
            print(json.dumps({"mode":mode, "core_symbol_count":len(old), "added_import":"fstat",
                              "old_sha256":digest(original), "new_sha256":digest(candidate),
                              "sdk_commit":verified["kit_commit"]}), flush=True)

            sodium, _ = versioned(sdk, mode, "libsodium")
            crossguid, _ = package(sdk, mode, "crossguid", "crossguid")
            event, _ = versioned(sdk, mode, "libevent")
            py, _ = package(sdk, mode, "cpython", "cpython")
            closure = [py]
            expected = {line.split()[0]:line.split()[-1] for line in
                        (py / "share/cpython-dependencies.txt").read_text().splitlines() if len(line.split()) == 3}
            python_archives = [py / "lib/libpython3.14.a"]
            for stem, family, archive in (("openssl", "openssl", "libssl.a"), ("expat", "expat", "libexpat.a"),
                                         ("sqlite", "sqlite", "libsqlite3.a"), ("bzip2", "bzip2", "libbz2.a"),
                                         ("xz", "liblzma", "liblzma.a"), ("zstd", "zstd", "libzstd.a")):
                prefix, _ = package(sdk, mode, family, stem, expected[stem])
                closure.append(prefix)
                python_archives.append(prefix / "lib" / archive)
                if family == "openssl":
                    python_archives.append(prefix / "lib/libcrypto.a")
            zlib = sdk / "lib/libz.a"
            # La fermeture Python a déjà sa propre attestation zlib ; ne pas
            # déduire une autre ABI d'une bibliothèque hôte.
            if digest(zlib) != expected["zlib"]:
                raise ValueError("zlib Python différente")
            python_archives.append(zlib)

            witnesses = [
                ("libsodium", TOOLS / "test-libsodium.c", "libsodium", [sodium],
                 [sodium / "lib/libsodium.a"]),
                ("crossguid", TOOLS / "test-crossguid.cpp", "crossguid", [crossguid],
                 [crossguid / "lib/libcrossguid.a"]),
                ("libevent", TOOLS / "test-libevent.c", "libevent_extra libevent_pthreads", [event],
                 [event / "lib" / name for name in ("libevent_core.a", "libevent_extra.a", "libevent_pthreads.a")]),
                ("cpython", python, "ps4kit-python", closure, python_archives),
            ]
            for family, source, pkg, roots, archives in witnesses:
                link(sdk, runtime, mode, source, pkg, roots, archives,
                     work / f"{mode}-{family}.elf", family, nm, env)
    print("Runtime candidat : huit liaisons de consommateurs C/C++ (Sodium, CrossGUID, libevent, CPython). Aucun test réel.")


if __name__ == "__main__":
    main()
