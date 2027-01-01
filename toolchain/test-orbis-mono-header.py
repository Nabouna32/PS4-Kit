#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Vérification C/C++ d'en-tête et d'objets constants ; aucune exécution Mono."""
import argparse
import hashlib
import os
from pathlib import Path
import runpy
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
API = runpy.run_path(str(HERE / "orbis-mono-header.py"))
FIELDS = {
    "MonoType": "data", "MonoClass": "element_class", "MonoVTable": "vtable",
    "MonoObject": "vtable", "MonoString": "chars", "MonoArray": "bounds",
    "MonoMethod": "klass", "MonoMethodNormal": "header", "MonoMethodPInvoke": "addr",
    "MonoGenericInst": "type_argv", "MonoGenericContext": "class_inst",
    "MonoMethodInflated": "context",
}


def digest(raw):
    return hashlib.sha256(raw).hexdigest()


def rejects(call, reason):
    try:
        call()
    except ValueError as exc:
        assert reason in str(exc), exc
    else:
        raise AssertionError(reason)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk", type=Path)
    args = parser.parse_args()
    fixture = (b"#ifndef _SCE_MONO_VM_H_\n" + API["GUARD"] +
               b"struct MonoA;\nstruct MonoB {\n};\nstruct MonoA {\n};\n#endif\n")
    block = (b"#ifndef __cplusplus\ntypedef struct MonoA MonoA;\n"
             b"typedef struct MonoB MonoB;\n#endif\n")
    assert API["tags"](fixture) == (b"MonoA", b"MonoB")
    assert API["tags"](fixture, complete=True) == (b"MonoB", b"MonoA")
    assert API["insert_aliases"](fixture) == fixture.replace(API["GUARD"], API["GUARD"] + block)
    rejects(lambda: API["insert_aliases"](b"struct MonoA;"), "garde")
    rejects(lambda: API["adapt"](fixture), "Source")
    coverage = (HERE.parent / "docs/evidence/openorbis-0.5.4.tsv").read_text().splitlines()
    assert coverage.count("différent\tinclude/orbis/libmonovm.h\tinclude/orbis/libmonovm.h") == 1
    print("Alias C, refus et couverture export : PASS")
    if args.sdk is None:
        return

    sdk = args.sdk.resolve(strict=True)
    raw = (sdk / "include/orbis/libmonovm.h").read_bytes()
    if digest(raw) == API["OUTPUT_SHA256"]:
        block = API["alias_block"](raw)
        assert raw.count(block) == 1
        raw = raw.replace(block, b"", 1)
    corrected = API["adapt"](raw)
    assert corrected.replace(API["alias_block"](raw), b"", 1) == raw
    rejects(lambda: API["adapt"](corrected), "Source")
    tags = [n.decode() for n in API["tags"](raw)]
    types = [n.decode() for n in API["tags"](raw, complete=True)]
    assert len(tags) == 32 and len(types) == 14 and set(FIELDS) <= set(types)

    with tempfile.TemporaryDirectory(prefix="mono-c-header-") as temp:
        path = Path(temp)
        for directory, header in (("original", raw), ("candidate", corrected)):
            inc = path / directory / "orbis"
            inc.mkdir(parents=True)
            (inc / "libmonovm.h").write_bytes(header)
        major = next(line.split("=", 1)[1] for line in
                     (HERE / "orbis-runtime.lock").read_text().splitlines()
                     if line.startswith("LLVM_VERSION=")).split(".")[0]
        for mode in ("host", "debug", "release"):
            env = dict(os.environ)
            if mode == "host":
                env.pop("PS4_KIT_MODE", None)
                cc, cxx = "clang-" + major, "clang++-" + major
            else:
                env["PS4_KIT_MODE"] = mode
                cc, cxx = sdk / "bin/ps4-kit-cc", sdk / "bin/ps4-kit-c++"
            headers = "#include <orbis/libmonovm.h>\n#include <orbis/libmonovm.h>\n"
            source = path / "proof.c"
            source.write_text(headers)
            old = subprocess.run([cc, "-std=c17", "-I" + str(path / "original"),
                                  "-fsyntax-only", source], env=env, capture_output=True, text=True)
            assert old.returncode and "MonoClass" in old.stderr, old.stderr
            source_cpp = path / "proof.cpp"
            source_cpp.write_text(headers)
            preprocess = [subprocess.check_output([cxx, "-std=c++20", "-E", "-P",
                          "-I" + str(path / directory), source_cpp], env=env)
                          for directory in ("original", "candidate")]
            assert preprocess[0].split() == preprocess[1].split()
            layouts = []
            for directory, suffix, driver, std in (
                ("original", "cpp", cxx, "c++20"), ("candidate", "cpp", cxx, "c++20"),
                ("candidate", "c", cc, "c17")
            ):
                cpp = suffix == "cpp"
                align = "alignof" if cpp else "_Alignof"
                checks = "".join(
                    (f"static_assert(__is_same({name},struct {name}));\n" if cpp else
                     f'_Static_assert(__builtin_types_compatible_p({name},struct {name}),"alias");\n')
                    for name in tags)
                values = [value for name in types for value in (f"sizeof({name})", f"{align}({name})")]
                values.extend(f"offsetof({name},{field})" for name, field in FIELDS.items())
                src = path / ("proof." + suffix)
                src.write_text(headers + "#include <stddef.h>\n" + checks +
                               "__attribute__((used)) const uint64_t proof[] = {" +
                               ", ".join(values) + "};\n")
                obj = path / "proof.o"
                data = path / "proof.bin"
                subprocess.run([driver, "-std=" + std, "-I" + str(path / directory),
                                "-c", src, "-o", obj], env=env, check=True)
                data.unlink(missing_ok=True)
                subprocess.run(["llvm-objcopy", "--dump-section", ".rodata=" + str(data), obj],
                               env=env, check=True)
                layouts.append(data.read_bytes())
            assert len(layouts[0]) == (2*len(types) + len(FIELDS))*8
            assert layouts[0] == layouts[1] == layouts[2]
            print(mode, "32 alias, 14 tailles/alignements, 12 offsets, C++ intact :",
                  digest(layouts[0]))
    print("9 objets constants, aucun lien ni exécution")

if __name__ == "__main__":
    main()
