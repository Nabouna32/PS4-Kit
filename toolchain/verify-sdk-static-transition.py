#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Compare build inputs of an existing static provider across SDK exports.

An exact old provider proof remains mandatory; this module establishes only
the transition between two verified SDKs. Output archives retain their
original provenance. A successful decision requires a fresh consumer link.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import runpy
import sys
import tarfile

ABI_KEYS = ("schema_version", "name", "headers_lock_sha256", "native_lock_sha256",
            "runtime_lock_sha256", "openorbis_sha256", "mesa_tree",
            "native_proof_sha256", "clock_runtime_lock_sha256", "exported_archives",
            "prepared_runtime", "capabilities")
RUNTIME_PATHS = {"lib/kit-core.o", "lib/release/kit-core.o", "lib/libc.a",
                 "runtime/ps4_fileat.cpp"}
PACKAGING_PATHS = {"bin/app-runtime.lock.json", "bin/ps4-kit-package-check",
                   "bin/ps4-kit-sfo-info"}
HEADER = re.compile(r"^(?:include|libc-overlay)/[A-Za-z0-9_./+-]+\.(?:h|hpp)$")


def need(condition, reason):
    if not condition:
        raise ValueError(reason)


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def read_verified(root, verifier):
    root = root.absolute()
    need(root.resolve() == root, "SDK redirigé")
    path = root / "sdk-manifest.json"
    raw = path.read_bytes()
    identity = hashlib.sha256(raw).hexdigest()
    verifier(root, expect_manifest_sha256=identity)
    need(path.read_bytes() == raw, "SDK modifié pendant la vérification")
    return json.loads(raw), identity


def classify(before, after):
    need(all(before.get(k) == after.get(k) for k in ABI_KEYS),
         "Contrat ABI, compilateur ou fournisseur exporté modifié")
    a, b = before["files"], after["files"]
    need(set(a) <= set(b), "Fichier SDK retiré")
    delta = {name for name in b if a.get(name) != b[name]}
    headers = sorted(name for name in delta if HEADER.fullmatch(name))
    runtime = sorted(delta & RUNTIME_PATHS)
    packaging = sorted(delta & PACKAGING_PATHS)
    need(delta == set(headers + runtime + packaging),
         "Entrée SDK non classée : " + ", ".join(sorted(delta - set(headers + runtime + packaging))))
    return headers, runtime, packaging


def header_tokens(roots, changed):
    # Match include/import directives, rather than arbitrary common words in
    # comments. Retain the stems of directly changed headers as a conservative
    # guard for macro-generated includes in the provider sources.
    names = {Path(name).name.lower().encode() for name in changed}
    direct = {Path(name).stem.lower().encode() for name in changed}
    paths = set(changed)
    if not names:
        return set()
    entries = []
    for root in roots:
        for folder in ("include", "libc-overlay"):
            base = root / folder
            if base.is_dir():
                entries.extend((root, p) for p in base.rglob("*") if p.is_file())
    pattern = re.compile(rb"(?m)^\s*#\s*(?:include|include_next|import)\s*[<\"]([^>\"\r\n]+)[>\"]")
    while True:
        more = set()
        for root, path in entries:
            rel = path.relative_to(root).as_posix()
            if rel in paths:
                continue
            includes = {line.rsplit(b"/", 1)[-1].lower()
                        for line in pattern.findall(path.read_bytes())}
            if includes & names:
                paths.add(rel)
                more.add(path.name.lower().encode())
        if more <= names:
            break
        names |= more
    return names | direct

def inspect_sources(sources, tokens):
    checked = []
    for path, expected in sources:
        need(path.is_file() and path.resolve() == path and digest(path) == expected,
             "Archive source absente ou différente")
        count = 0
        with tarfile.open(path, "r:*") as archive:
            for member in archive:
                if not member.isfile():
                    continue
                need(member.size <= 64 * 1024 * 1024, "Source trop volumineuse pour une preuve conservative")
                stream = archive.extractfile(member)
                need(stream is not None, "Source illisible")
                data = stream.read().lower()
                need(not any(token in data for token in tokens),
                     "En-tête SDK potentiellement consommé : " + member.name)
                count += 1
        need(count > 0 and digest(path) == expected, "Source vide ou modifiée")
        checked.append({"sha256": expected, "files": count})
    return checked


def transition(reference, candidate, sources, verifier):
    before, previous = read_verified(reference, verifier)
    after, current = read_verified(candidate, verifier)
    headers, runtime, packaging = classify(before, after)
    tokens = header_tokens((reference, candidate), headers)
    need(not headers or sources, "En-tête SDK modifié sans sources de compilation attestées")
    checked = inspect_sources(sources, tokens) if tokens else []
    need(digest(reference / "sdk-manifest.json") == previous and
         digest(candidate / "sdk-manifest.json") == current, "SDK modifié")
    return {"reference": previous, "candidate": current, "state": "relink_required",
            "unused_header_candidates": headers, "runtime": runtime,
            "packaging": packaging, "sources": checked}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--reference", type=Path, required=True)
    parser.add_argument("--candidate", type=Path, required=True)
    parser.add_argument("--source", nargs=2, action="append", default=[], metavar=("ARCHIVE", "SHA256"))
    args = parser.parse_args()
    verifier = runpy.run_path(str(Path(__file__).with_name("verify-orbis-sdk.py")))["verify"]
    try:
        print(json.dumps(transition(args.reference, args.candidate,
                                    [(Path(p), h) for p, h in args.source], verifier),
                         indent=2))
    except (OSError, KeyError, TypeError, ValueError, tarfile.TarError) as error:
        parser.exit(1, f"Transition statique non démontrée : {error}\n")


if __name__ == "__main__":
    main()
