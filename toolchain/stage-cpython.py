#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Archive standard stockée, reproductible, avec métadonnées runtime vérifiées."""
import ast
import json
from pathlib import Path
import sys
import zipfile


def stage(source: Path, build: Path, dst: Path) -> None:
    base = source / "Lib"
    if not base.is_dir():
        raise SystemExit("Bibliothèque standard absente")
    generated = build / (build / "pybuilddir.txt").read_text().strip()
    candidates = list(generated.glob("_sysconfigdata_*.py"))
    if len(candidates) != 1:
        raise SystemExit("Métadonnées sysconfig ambiguës")
    data_file = candidates[0]
    tree = ast.parse(data_file.read_text())
    matches = [
        ast.literal_eval(node.value)
        for node in tree.body
        if isinstance(node, ast.Assign)
        and any(isinstance(t, ast.Name) and t.id == "build_time_vars" for t in node.targets)
    ]
    if len(matches) != 1 or not isinstance(matches[0], dict):
        raise SystemExit("Métadonnées sysconfig non valides")
    # Conserver les preuves d'ABI et capacités runtime ; ne pas publier de
    # chemins machine ou recettes d'extension dynamique non prises en charge.
    keys = {
        "ABIFLAGS", "SOABI", "MULTIARCH", "MACHDEP", "VERSION", "LDVERSION",
        "Py_DEBUG", "Py_ENABLE_SHARED", "Py_GIL_DISABLED", "prefix", "exec_prefix",
        "host_prefix", "host_exec_prefix", "WITH_PYMALLOC", "WITH_MIMALLOC",
        "WITH_VALGRIND", "WITH_DTRACE", "WITH_DOC_STRINGS", "SHLIB_SUFFIX",
        "Py_HASH_ALGORITHM", "PY_BUILTIN_HASHLIB_HASHES",
    }
    config = {
        key: value
        for key, value in matches[0].items()
        if (key in keys or key.startswith(("HAVE_", "SIZEOF_", "ALIGNOF_")))
        and isinstance(value, (str, int))
        and (not isinstance(value, str) or not any(c in value for c in ("/tmp/", "/home/", "\\")))
    }
    for key in ("SOABI", "VERSION", "prefix", "exec_prefix", "SIZEOF_VOID_P"):
        if key not in config:
            raise SystemExit(f"Clé sysconfig requise absente : {key}")
    if config["SIZEOF_VOID_P"] != 8:
        raise SystemExit("ABI de pointeur inattendue")
    generated_py = ("# Métadonnées runtime du Kit, compilation d'extensions non prise en charge.\n"
                    f"build_time_vars = {dict(sorted(config.items()))!r}\n").encode()
    generated_json = (json.dumps(config, sort_keys=True, indent=2) + "\n").encode()
    entries: dict[str, bytes] = {
        data_file.name: generated_py,
        data_file.name.replace("_sysconfigdata_", "_sysconfig_vars_").replace(".py", ".json"): generated_json,
    }
    skip = {"test", "tests", "__pycache__", "idle_test", "turtledemo", "ensurepip"}
    for path in base.rglob("*"):
        rel = path.relative_to(base)
        if any(part in skip for part in rel.parts):
            continue
        if path.is_symlink():
            raise SystemExit(f"Lien symbolique inattendu : {rel}")
        if path.is_file() and path.suffix not in {".pyc", ".pyo", ".so", ".dll", ".dylib", ".exe"}:
            name = rel.as_posix()
            if name in entries:
                raise SystemExit(f"Entrée ZIP dupliquée : {name}")
            entries[name] = path.read_bytes()
    for name in ("encodings/__init__.py", "ssl.py", "compression/zstd/__init__.py", "sqlite3/__init__.py"):
        if name not in entries:
            raise SystemExit(f"Ressource standard absente : {name}")
    with zipfile.ZipFile(dst, "x", compression=zipfile.ZIP_STORED) as archive:
        for name, contents in sorted(entries.items()):
            info = zipfile.ZipInfo(name, (1980, 1, 1, 0, 0, 0))
            info.create_system = 3
            info.external_attr = 0o100644 << 16
            archive.writestr(info, contents)
    with zipfile.ZipFile(dst) as archive:
        if archive.testzip() is not None:
            raise SystemExit("ZIP standard corrompu")
        if any(i.compress_type != zipfile.ZIP_STORED for i in archive.infolist()):
            raise SystemExit("Compression d'amorçage inattendue")
    print(f"ZIP standard : {len(entries)} fichiers")


if __name__ == "__main__":
    if len(sys.argv) != 4:
        raise SystemExit("Usage : stage-cpython.py SOURCE BUILD ZIP")
    stage(*(Path(arg).resolve() for arg in sys.argv[1:]))
