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
import posixpath
from pathlib import Path
import re
import runpy
import sys
import tarfile
import tempfile

ABI_KEYS = ("schema_version", "name", "headers_lock_sha256", "native_lock_sha256",
            "runtime_lock_sha256", "openorbis_sha256", "mesa_tree",
            "native_proof_sha256", "clock_runtime_lock_sha256", "exported_archives",
            "prepared_runtime", "capabilities")
RUNTIME_PATHS = {"lib/kit-core.o", "lib/release/kit-core.o", "lib/libc.a",
                 "runtime/ps4_fileat.cpp", "link-wraps.txt", "cmake/application.cmake",
                 "lib/cmake/PS4Kit/PS4KitConfig.cmake"}
# Preserve the existing transition report's "packaging" field for
# host-only tools. provider-info and medialibrary-bank are never static
# compilation inputs; the latter records an already built archive bank.
PACKAGING_PATHS = {"bin/app-runtime.lock.json", "bin/ps4-kit-package-check",
                   "bin/ps4-kit-sfo-info", "bin/ps4-kit-provider-info",
                   "bin/ps4-kit-medialibrary-bank"}
HEADER = re.compile(r"^(?:include|libc-overlay)/[A-Za-z0-9_./+-]+\.(?:h|hpp)$")


def need(condition, reason):
    if not condition:
        raise ValueError(reason)


def digest(path, algorithm="sha256"):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, algorithm).hexdigest()


def read_verified(root, verifier):
    root = root.absolute()
    need(root.resolve() == root, "SDK redirigé")
    path = root / "sdk-manifest.json"
    raw = path.read_bytes()
    identity = hashlib.sha256(raw).hexdigest()
    verifier(root, expect_manifest_sha256=identity)
    need(path.read_bytes() == raw, "SDK modifié pendant la vérification")
    return json.loads(raw), identity


def snapshot_verified_manifest(root, verifier, cache):
    """Store only the verified manifest before recycling old SDK directories."""
    _, fingerprint = read_verified(root, verifier)
    raw = (root/"sdk-manifest.json").read_bytes()
    need(hashlib.sha256(raw).hexdigest() == fingerprint, "SDK modifié pendant la sauvegarde")
    cache.mkdir(parents=True, exist_ok=True)
    need(cache.resolve() == cache and cache.is_dir(), "Cache manifeste redirigé")
    dest = cache/(fingerprint+".json")
    if dest.exists() or dest.is_symlink():
        need(dest.is_file() and not dest.is_symlink() and dest.read_bytes() == raw,
             "Manifeste historique différent")
    else:
        with tempfile.TemporaryDirectory(dir=cache) as temp:
            stage=Path(temp)/"manifest.json"
            stage.write_bytes(raw)
            # Hard link ensures a simultaneous writer cannot be overwritten.
            try:
                dest.hardlink_to(stage)
            except FileExistsError:
                need(not dest.is_symlink() and dest.read_bytes() == raw, "Manifeste historique divergent")
    return dest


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
    # The standard compiler searches SDK/include, not the public
    # subdirectories. Keep both PS4 Kit and Orbis qualified names:
    # orbis/_types/Np.h is neither a local np.h nor an identifier "np".
    def namespace(rel):
        for name in ("ps4-kit", "orbis"):
            if rel.startswith("include/" + name + "/"):
                return name
        return None

    def qualified(rel):
        return namespace(rel) is not None

    def include_name(rel):
        return (rel.removeprefix("include/") if qualified(rel) else Path(rel).name).lower().encode()

    paths = set(changed)
    direct = {include_name(name).rsplit(b".", 1)[0] for name in changed}
    if not paths:
        return set()
    entries = []
    for root in roots:
        for folder in ("include", "libc-overlay"):
            base = root / folder
            if base.is_dir():
                entries.extend((root, p) for p in base.rglob("*") if p.is_file())
    pattern = re.compile(rb"(?m)^\s*#\s*(?:include|include_next|import)\s*([<\"])([^>\"\r\n]+)[>\"]")
    # Keep the original conservative basename behavior for headers outside
    # the explicit public namespace, including transitive dependencies.
    while True:
        ordinary = {include_name(name) for name in paths if not qualified(name)}
        namespaced = {include_name(name) for name in paths if qualified(name)}
        more = set()
        lower_paths = {name.lower() for name in paths}
        for root, path in entries:
            rel = path.relative_to(root).as_posix()
            if rel in paths:
                continue
            for delimiter, literal in pattern.findall(path.read_bytes()):
                include = posixpath.normpath(literal.decode("utf-8", errors="replace")).lower()
                if include.rsplit("/", 1)[-1].encode() in ordinary or include.encode() in namespaced:
                    more.add(rel)
                    break
                # A quoted sibling/relative include can reach the same
                # namespaced header without spelling its full include path.
                if delimiter == b'"':
                    relative = posixpath.normpath(posixpath.join(posixpath.dirname(rel), include))
                    if relative in lower_paths:
                        more.add(rel)
                        break
        if not more:
            break
        paths |= more
    tokens = {include_name(name) for name in paths} | direct
    for name in paths:
        if namespace(name):
            # A nonstandard include search root exposes the bare basenames.
            # Keep explicit references to that root, not unrelated words.
            tokens.add(("include/" + namespace(name)).encode())
    return tokens


def cmake_local_alias_declarations(data):
    """Exclude declarations of an imported target's own alias, not SDK use."""
    alias_block = re.compile(
        rb"(?m)^[ \t]*if\(not target (ps4kit::[a-z0-9_+-]+)\)[ \t]*\r?\n"
        rb"[ \t]*add_library\(\1 alias ([a-z0-9_+:-]+)\)[ \t]*\r?\n"
        rb"[ \t]*endif\(\)[ \t]*$")
    pairs = []
    def replace(match):
        alias, target = match.groups()
        # The alias must name an imported static target declared in this
        # exact file, not a target resolved from the SDK or another package.
        if target.startswith(b"ps4kit::") or not re.search(
            rb"(?m)^[ \t]*add_library\(" + re.escape(target) +
            rb" static imported\)[ \t]*$", data):
            return match.group(0)
        pairs.append((alias, target))
        return b""
    result = alias_block.sub(replace, data)
    for alias, target in pairs:
        # A companion collision check can only raise a configuration error.
        # It neither reads options nor links to the SDK's target.
        guard = (rb"(?m)^[ \t]*if\(target " + re.escape(alias) + rb" and not target " +
                 re.escape(target) + rb"\)[ \t]*\r?\n"
                 rb"[ \t]*message\(fatal_error \"[^\"\r\n]*\"\)[ \t]*\r?\n"
                 rb"[ \t]*endif\(\)[ \t]*$")
        result = re.sub(guard, b"", result)
    return result


def inspect_sources(sources, tokens, *, cmake_package=False):
    # A byte-substring prefilter avoids repeatedly running a boundary regex
    # over whole unrelated translation units. Keep the exact regex decision.
    token_patterns = [(token, re.compile(rb"(?<![a-z0-9_])" + re.escape(token) +
                                         rb"(?![a-z0-9_])")) for token in sorted(tokens)]
    namespace_patterns = []
    for namespace in (b"ps4-kit", b"orbis"):
        if not any(token.startswith(namespace + b"/") for token in tokens):
            continue
        escaped = re.escape(namespace)
        # Full paths, split CMake path arguments, relative -I and
        # macro-constructed includes can expose the bare headers.
        pattern = (rb"(?m:^\s*#\s*define\s+(?:[a-z_][a-z0-9_]*)?(?:include|header)[a-z0-9_]*(?:\([^()\r\n]*\))?[^\r\n]*" + escaped + rb"/)|"
                   rb"(?:-i|-isystem|-iquote|-idirafter|include_directories)"
                   rb"[^\r\n]*[/\"']" + escaped + rb"(?:[/\"'\s]|$)|"
                   rb"(?:-i|-isystem|-iquote|-idirafter)\s*" + escaped +
                   rb"(?:[/\s]|$)")
        namespace_patterns.append((namespace, re.compile(pattern)))
    cmake_pattern = re.compile(rb"(?<![a-z0-9_-])ps4kit(?![a-z0-9_-]|:(?!:))")
    checked = []
    for path, expected in sources:
        need(path.is_file() and path.resolve() == path and digest(path) == expected,
             "Archive source absente ou différente")
        count = 0
        def check(data, name):
            # A standalone Markdown repository link is a reference to an
            # external project, not a header or generated include. Retain all
            # other prose, code examples and build inputs in the scan.
            if Path(name).suffix.lower()==".md":
                data = re.sub(rb"(?m)^[ \t]*(?:[-*][ \t]+)?\[[A-Za-z0-9_+-]+\]\(https://github\.com/[A-Za-z0-9._-]+/[A-Za-z0-9._-]+\),?[ \t]*$",b"",data)
            lowered=data.lower()
            need(not any(token in lowered and pattern.search(lowered)
                         for token, pattern in token_patterns),
                 "En-tête SDK potentiellement consommé : " + name)
            for namespace, pattern in namespace_patterns:
                need(namespace not in lowered or not pattern.search(lowered),
                     "Chemin SDK namespacé potentiellement consommé : " + name)
            # PS4Kit is a CMake package name, not the prefix of every
            # unrelated header such as FFmpeg's ps4kit-fd.h.
            if cmake_package:
                # The local imported-target alias emitted by a provider is
                # not a call to find_package(PS4Kit) or a dependency on an
                # imported SDK target. Do not ignore other package references.
                cmake_data = (cmake_local_alias_declarations(lowered)
                              if Path(name).suffix.lower() == ".cmake" else lowered)
                need(b"ps4kit" not in cmake_data or not cmake_pattern.search(cmake_data),
                     "Configuration CMake SDK potentiellement consommée : " + name)
        if not re.search(r"\.(?:tar(?:\.(?:gz|xz|bz2))?|tgz|tbz2)$",path.name,re.I):
            need(path.stat().st_size <= 64 * 1024 * 1024, "Entrée de compilation trop volumineuse")
            check(path.read_bytes(), path.name)
            count = 1
        else:
            with tarfile.open(path, "r:*") as archive:
                for member in archive:
                    if not member.isfile():
                        continue
                    need(member.size <= 64 * 1024 * 1024, "Source trop volumineuse pour une preuve conservative")
                    stream = archive.extractfile(member)
                    need(stream is not None, "Source illisible")
                    check(stream.read(), member.name)
                    count += 1
        need(count > 0 and digest(path) == expected, "Source vide ou modifiée")
        checked.append({"sha256": expected, "files": count})
    return checked


def locked_archive_name(data):
    # Some source locks (libzip) name the direct archive "source".
    # Both formats are already part of the verified package inventory.
    url = data.get("url",data.get("source"))
    if not isinstance(url, str) or not url.startswith("https://"):
        return None
    # Codeload commit tarballs have no extension in the URL. The local
    # source inventory uses repo-shortcommit.tar.gz; its digest, never just
    # the file name, remains the admission criterion.
    git = re.fullmatch(r"https://codeload\.github\.com/[A-Za-z0-9._-]+/([A-Za-z0-9._-]+)/tar\.gz/([0-9a-f]{40})", url)
    if git:
        if data.get("commit") != git[2]:
            raise ValueError("Commit Codeload différent du verrou")
        return git[1] + "-" + git[2][:7] + ".tar.gz"
    # Gitiles archive URLs carry only the commit in the final segment.
    gitiles = re.fullmatch(r"https://[A-Za-z0-9.-]+\.googlesource\.com/(?:[A-Za-z0-9._-]+/)*([A-Za-z0-9._-]+)/\+archive/([0-9a-f]{40})\.tar\.gz", url)
    if gitiles:
        if data.get("commit") != gitiles[2]:
            raise ValueError("Commit Gitiles différent du verrou")
        return gitiles[1] + "-" + gitiles[2][:7] + ".tar.gz"
    return url.rsplit("/", 1)[-1]


def local_archive_choices(name, roots, provider):
    # The source record identifies bytes by digest. Some existing local
    # archives use a version, full commit, or the Kit family name rather than
    # the upstream short-commit spelling. Search only these source roots and
    # related basenames; never infer identity from a filename.
    direct = [root/name for root in roots if (root/name).is_file()]
    pattern = re.fullmatch(r"([A-Za-z0-9._+-]+?)-(?:[0-9a-f]{7,40}|v?[0-9]+(?:\.[0-9]+)+(?:[A-Za-z0-9._+-]*))\.(?:tar\.(?:gz|xz|bz2)|tgz|tbz2)",name,re.I)
    prefixes = {pattern[1].casefold()} if pattern else set()
    prefixes.update(x.removeprefix("ps4-kit-").casefold() for x in provider.parts
                    if x.startswith("ps4-kit-") and x!="ps4-kit-")
    for root in roots:
        if not root.is_dir():
            continue
        direct.extend(sorted(p for p in root.iterdir()
                             if p.is_file() and any(p.name.casefold().startswith(prefix+"-") for prefix in prefixes)
                             and re.fullmatch(r"[A-Za-z0-9._+-]+\.(?:tar\.(?:gz|xz|bz2)|tgz|tbz2)",p.name)))
    return list(dict.fromkeys(direct))


def local_prepared_sources(provider, files, repository):
    """Recognize the two attested local-source formats, without rebuilding."""
    result = []
    egl = "share/orbis-egl-compat-source.sha256"
    if egl in files:
        row=(provider/egl).read_text().split()
        need(len(row)==2 and re.fullmatch(r"[a-f0-9]{64}",row[0]) and
             row[1]=="https://github.com/Nabouna32/PS4-Kit","Source EGL locale non attestée")
        source=repository/"gpu/orbis-egl-compat/compat.c"
        need(source.is_file() and source.resolve()==source and digest(source)==row[0],
             "Source EGL locale absente ou différente")
        result.append((source,row[0]))
    receipt="share/sdl2-prepared.json"
    if receipt in files:
        need({"share/sdl2-build.json","share/sdl2.lock.json"}<=files.keys(),
             "Provenance SDL2 locale incomplète")
        raw=(provider/receipt).read_bytes()
        record=json.loads(raw)
        build=json.loads((provider/"share/sdl2-build.json").read_text())
        lock=json.loads((provider/"share/sdl2.lock.json").read_text())
        identity=record["source_inventory_sha256"]
        need(build["prepared_receipt_sha256"]==files[receipt] and
             build["source_lock_sha256"]==files["share/sdl2.lock.json"] and
             identity==build["source_inventory_sha256"]==lock["source_inventory_sha256"],
             "Provenance SDL2 divergente")
        root=repository/"build/sdl2-orbis-qualification/source"
        local_receipt=root/"ps4-kit-sdl2-prepared.json"
        need(root.is_dir() and root.resolve()==root and local_receipt.is_file() and
             local_receipt.resolve()==local_receipt and local_receipt.read_bytes()==raw,
             "Source SDL2 préparée absente ou différente")
        paths=list(root.rglob("*"))
        need(all(p.resolve()==p and not p.is_symlink() and (p.is_dir() or p.is_file()) for p in paths),
             "Entrée SDL2 non régulière")
        entries=record["files"]
        need(isinstance(entries,dict) and entries and
             {p.relative_to(root).as_posix() for p in paths if p.is_file()}==
             set(entries)|{"ps4-kit-sdl2-prepared.json"},"Inventaire SDL2 différent")
        for name,fingerprint in sorted(entries.items()):
            need(isinstance(name,str) and Path(name).as_posix()==name and
                 not Path(name).is_absolute() and ".." not in Path(name).parts and
                 re.fullmatch(r"[a-f0-9]{64}",fingerprint),"Entrée SDL2 invalide")
            path=root/name
            need(path.is_file() and path.resolve()==path and digest(path)==fingerprint,
                 "Entrée SDL2 modifiée : "+name)
            result.append((path,fingerprint))
    return result


def provider_sources(provider, manifest, expected, archives):
    """Use only source records contained in an independently verified package."""
    inspector = runpy.run_path(str(Path(__file__).resolve().parents[1] / "scripts/promote-provider.py"))
    files = inspector["verified_inventory"](provider, {manifest: expected})
    found = {}
    def add(name, fingerprint):
        if not isinstance(name, str) or not re.fullmatch(r"[A-Za-z0-9._+-]+\.(?:tar\.(?:gz|xz|bz2)|tgz|tbz2)", name):
            return
        need(re.fullmatch(r"(?:[0-9a-f]{64}|[0-9a-f]{128})", fingerprint or ""), "Empreinte archive source inconnue")
        need(name not in found or found[name] == fingerprint, "Origines source contradictoires")
        found[name] = fingerprint
    for name in files:
        if not name.startswith("share/"):
            continue
        path = provider / name
        if name.endswith(("-source.sha256", "-sources.sha256")):
            for row in path.read_text().splitlines():
                if row.lstrip().startswith("#"):
                    continue
                parts = row.split()
                if len(parts) == 2:
                    add(Path(parts[1]).name, parts[0])
        elif name.endswith(".lock.json"):
            data = json.loads(path.read_text())
            if isinstance(data, dict):
                # Single source records and the explicit nested structures
                # used by Matroska (EBML + Matroska) and Mbed TLS (one source).
                records = [data]
                if isinstance(data.get("source"), dict):
                    records.append(data["source"])
                if isinstance(data.get("sources"), dict):
                    records.extend(record for record in data["sources"].values() if isinstance(record,dict))
                for record in records:
                    fingerprint = record.get("sha256") or record.get("sha512")
                    if isinstance(fingerprint, str):
                        add(locked_archive_name(record), fingerprint)
    sources = []
    for name, fingerprint in sorted(found.items()):
        algorithm = "sha512" if len(fingerprint) == 128 else "sha256"
        choices = local_archive_choices(name, archives, provider)
        exact = next((path for path in choices if path.resolve() == path and
                      not path.is_symlink() and digest(path,algorithm) == fingerprint),None)
        need(exact is not None, "Archive de construction vérifiée absente : " + name)
        sources.append((exact, fingerprint if algorithm=="sha256" else digest(exact)))
    sources.extend(local_prepared_sources(provider,files,Path(__file__).resolve().parents[1]))
    need(sources, "Aucune source attestée dans le paquet")
    sources.extend((provider/name, checksum) for name, checksum in files.items()
                   if Path(name).suffix in (".patch", ".h", ".hpp", ".cmake", ".pc"))
    return sources


def transition(reference, candidate, sources, verifier, *, reference_sha=None):
    if reference.is_file():
        # A previously verified manifest is sufficient for comparison. Its
        # expected SHA is tied to the provider's historical qualified origin.
        need(reference.resolve() == reference and reference_sha is not None,
             "Identité du manifeste historique requise")
        raw = reference.read_bytes()
        previous = hashlib.sha256(raw).hexdigest()
        need(previous == reference_sha, "Manifeste historique différent")
        before = json.loads(raw)
        roots = (candidate,)
        old_manifest = reference
    else:
        before, previous = read_verified(reference, verifier)
        roots = (reference, candidate)
        old_manifest = reference / "sdk-manifest.json"
    after, current = read_verified(candidate, verifier)
    headers, runtime, packaging = classify(before, after)
    tokens = header_tokens(roots, headers)
    # link-wraps.txt is only read at final link by the compiler driver and
    # CMake EXE_LINKER_FLAGS. application.cmake also changes app target
    # sources: a static provider using the helper is not assumed compatible.
    if "cmake/application.cmake" in runtime:
        tokens.update({b"application.cmake",b"ps4_kit_app"})
    # The generated package serves application targets (including Graphics).
    # If a provider's attested compilation inputs use it, do not infer that
    # their compile options or imported targets stayed unchanged.
    cmake_package="lib/cmake/PS4Kit/PS4KitConfig.cmake" in runtime
    if cmake_package:
        tokens.update({b"ps4kitconfig", b"ps4kitconfig.cmake", b"ps4kit-config.cmake",
                       b"ps4kit_dir", b"_ps4kit_root", b"_ps4kit_providers",
                       b"ps4_kit_graphics_providers", b"ps4_kit_link_mesa",
                       b"ps4_kit_app"})
    need(not (tokens or cmake_package) or sources, "Entrée SDK modifiée sans sources de compilation attestées")
    checked = inspect_sources(sources, tokens, cmake_package=cmake_package) if tokens or cmake_package else []
    need(digest(old_manifest) == previous and
         digest(candidate / "sdk-manifest.json") == current, "SDK modifié")
    return {"reference": previous, "candidate": current, "state": "relink_required",
            "unused_header_candidates": headers, "runtime": runtime,
            "packaging": packaging, "sources": checked}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--reference", type=Path, required=True)
    parser.add_argument("--candidate", type=Path, required=True)
    parser.add_argument("--reference-sha", help="Empreinte de référence attestée si fichier manifeste")
    parser.add_argument("--source", nargs=2, action="append", default=[], metavar=("ARCHIVE", "SHA256"))
    parser.add_argument("--provider", type=Path)
    parser.add_argument("--provider-manifest", nargs=2, metavar=("RELATIVE_PATH", "SHA256"))
    parser.add_argument("--archive-dir", action="append", type=Path, default=[])
    args = parser.parse_args()
    verifier = runpy.run_path(str(Path(__file__).with_name("verify-orbis-sdk.py")))["verify"]
    try:
        sources = [(Path(p), h) for p, h in args.source]
        if args.provider is not None:
            need(args.provider_manifest is not None, "Manifeste fournisseur obligatoire")
            sources += provider_sources(args.provider, *args.provider_manifest, args.archive_dir)
        print(json.dumps(transition(args.reference, args.candidate, sources, verifier, reference_sha=args.reference_sha),
                         indent=2))
    except (OSError, KeyError, TypeError, ValueError, tarfile.TarError) as error:
        parser.exit(1, f"Transition statique non démontrée : {error}\n")


if __name__ == "__main__":
    main()
