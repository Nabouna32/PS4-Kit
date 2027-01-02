#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Vérifier ou récupérer une source unique verrouillée, sans lancer de build."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import runpy
import ssl
import stat
import sys
import tempfile
import time
from urllib.error import URLError
from urllib.parse import urlsplit
from urllib.request import build_opener, HTTPSHandler, HTTPRedirectHandler, Request

ROOT = Path(__file__).resolve().parents[1]
TOOLS = ROOT / "toolchain"
PORT_SOURCES = ("glm", "tomlplusplus", "earcut", "fast-float", *runpy.run_path(str(TOOLS/"port-qualify.py"))["PROVIDERS"])
# Existing single-archive recipes whose origin and SHA are already recorded.
# Source availability does not imply a new automated port/build recipe.
SOURCE_ONLY = ("exiv2", "flatbuffers", "fmt", "fribidi", "harfbuzz", "lcms2", "lerc",
               "libavif", "libdeflate", "libdvbpsi", "libjpeg-turbo", "libjxl", "libplist",
               "libpng", "libunibreak", "lz4", "mariadb", "nlohmann-json", "pcre2", "pugixml",
               "spdlog", "taglib", "libass", "tinyxml2", "utfcpp")
SOURCES = (*PORT_SOURCES, *SOURCE_ONLY)
MAX_BYTES = 256 * 1024 * 1024
TIMEOUT = 15
DEADLINE = 120
ORIGINS = {"github.com", "codeload.github.com", "chromium.googlesource.com", "download.libsodium.org", "download.videolan.org", "dlm.mariadb.com"}
GITHUB_REDIRECTS = {"github.com", "codeload.github.com", "release-assets.githubusercontent.com",
                    "objects.githubusercontent.com"}


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def validate_url(url, allowed):
    parsed = urlsplit(url)
    require(parsed.scheme == "https" and parsed.hostname in allowed
            and parsed.username is None and parsed.password is None
            and parsed.port in (None, 443) and parsed.path.startswith("/")
            and not parsed.fragment, "URL ou redirection HTTPS non autorisée")
    return parsed.hostname


def lock_record(component):
    require(component in SOURCES, "Source unique non enregistrée")
    lock_path = TOOLS / ("mariadb-connector-c.lock.json" if component == "mariadb" else component + ".lock.json")
    require(lock_path.is_file() and lock_path.resolve() == lock_path, "Verrou source absent ou redirigé")
    data = json.loads(lock_path.read_text())
    url, digest = data["url"], data["sha256"]
    require(isinstance(url, str) and isinstance(digest, str)
            and re.fullmatch(r"[a-f0-9]{64}", digest), "Identité source non attestée")
    origin = validate_url(url, ORIGINS)
    allowed = GITHUB_REDIRECTS if origin in GITHUB_REDIRECTS else {origin}
    return data, allowed


def read_lock(component):
    data, allowed = lock_record(component)
    return data["url"], data["sha256"], allowed


def source_catalog():
    entries = []
    for component in sorted(SOURCES):
        data, _ = lock_record(component)
        entries.append({"component": component, "version": data.get("version"),
                        "url": data["url"], "sha256": data["sha256"],
                        "port_command": component in PORT_SOURCES})
    return {"schema_version": 1, "sources": entries,
            "scope": "single_archive_sources", "network_access": False}


def checked_path(archive):
    archive = archive.absolute()
    parent = archive.parent
    require(parent.is_dir() and parent.resolve() == parent and archive.resolve() == archive,
            "Dossier source absent, redirigé ou chemin non canonique")
    return archive


def verify_existing(archive, expected, limit=MAX_BYTES):
    # O_NOFOLLOW et le contrôle du type précèdent toute lecture.
    require(archive.is_file() and not archive.is_symlink() and archive.resolve() == archive,
            "Archive absente ou redirigée")
    fd = os.open(archive, os.O_RDONLY | os.O_NOFOLLOW)
    with os.fdopen(fd, "rb") as stream:
        info = os.fstat(stream.fileno())
        require(stat.S_ISREG(info.st_mode) and 0 < info.st_size <= limit,
                "Taille de source vide ou hors budget")
        digest = hashlib.sha256()
        size = 0
        while data := stream.read(1024*1024):
            size += len(data)
            require(size <= limit, "Taille de source hors budget")
            digest.update(data)
        require(size == info.st_size and digest.hexdigest() == expected,
                "SHA-256 de source différent ; archive conservée sans remplacement")
    return archive


class LockedRedirect(HTTPRedirectHandler):
    def __init__(self, allowed):
        self.allowed = allowed

    def redirect_request(self, req, fp, code, msg, headers, newurl):
        validate_url(newurl, self.allowed)
        return super().redirect_request(req, fp, code, msg, headers, newurl)


def opener_for(allowed):
    return build_opener(HTTPSHandler(context=ssl.create_default_context()),
                        LockedRedirect(allowed))


def download(archive, url, expected, allowed, opener=None, limit=MAX_BYTES):
    archive = checked_path(archive)
    validate_url(url, allowed)
    if os.path.lexists(archive):
        return verify_existing(archive, expected, limit)
    opener = opener or opener_for(allowed)
    # Le fichier temporaire n'est jamais publié sans le SHA attendu.
    temporary = None
    try:
        start = time.monotonic()
        request = Request(url, headers={"User-Agent": "PS4-Kit source",
                                        "Accept-Encoding": "identity"})
        with opener.open(request, timeout=TIMEOUT) as response:
            validate_url(response.geturl(), allowed)
            require(response.status == 200, "Réponse source non complète")
            content_length = response.headers.get("Content-Length")
            if content_length is not None:
                require(re.fullmatch(r"[0-9]+", content_length)
                        and 0 < int(content_length) <= limit, "Taille annoncée hors budget")
            digest = hashlib.sha256()
            size = 0
            with tempfile.NamedTemporaryFile(dir=archive.parent, prefix=".ps4-kit-source-",
                                             delete=False) as stream:
                temporary = Path(stream.name)
                while data := response.read(1024*1024):
                    size += len(data)
                    require(size <= limit and time.monotonic()-start <= DEADLINE,
                            "Budget taille ou délai source dépassé")
                    digest.update(data)
                    stream.write(data)
                require(time.monotonic()-start <= DEADLINE, "Délai source dépassé")
                require(size > 0 and digest.hexdigest() == expected,
                        "SHA-256 de source différent ; rien publié")
                if content_length is not None:
                    require(size == int(content_length), "Taille de réponse incomplète")
                stream.flush()
                os.fsync(stream.fileno())
        checked_path(archive)
        # Publication atomique exclusive, protégée même si un autre
        # consommateur a créé le fichier pendant le téléchargement.
        try:
            os.link(temporary, archive, follow_symlinks=False)
        except FileExistsError:
            return verify_existing(archive, expected, limit)
        return verify_existing(archive, expected, limit)
    finally:
        if temporary is not None:
            temporary.unlink(missing_ok=True)


def source(component, archive, fetch=False):
    url, expected, allowed = read_lock(component)
    archive = checked_path(archive)
    if os.path.lexists(archive):
        return verify_existing(archive, expected)
    require(fetch, "Archive absente ; utiliser --download pour récupérer la source verrouillée")
    # Les lectures n'ont besoin d'aucune admission. Un téléchargement
    # borné est une allocation : utiliser le même garde lorsqu'installé.
    guard = runpy.run_path(str(ROOT/"scripts/disk_guard.py"))
    mode = os.environ.get("PS4_KIT_DISK_GUARD")
    require(mode in (None, "required"), "Mode d'admission invalide")
    fd = None
    inherited = "PS4_KIT_DISK_FD" in os.environ
    try:
        if mode == "required" or inherited or guard["installed_guard"]():
            fd = guard["admit"](archive.parent, MAX_BYTES, 5*guard["GB"])
        return download(archive, url, expected, allowed)
    finally:
        if fd is not None and not inherited:
            os.close(fd)


def main():
    parser = argparse.ArgumentParser(description=__doc__,
        epilog="Sélection SDL2 Orbis sans médias : ./ps4-kit source sdl2-orbis --directory DOSSIER [--download]")
    parser.add_argument("component", choices=SOURCES, nargs="?")
    parser.add_argument("--list", action="store_true", help="Lister versions et sources enregistrées, sans réseau")
    parser.add_argument("--json", action="store_true", help="Catalogue structuré avec --list")
    parser.add_argument("--archive", type=Path,
                        help="fichier source ; parent existant et non redirigé")
    parser.add_argument("--download", action="store_true", help="télécharger uniquement si absent")
    args = parser.parse_args()
    try:
        if args.list:
            if args.component or args.archive or args.download:
                raise ValueError("--list ne sélectionne ni archive ni téléchargement")
            result = source_catalog()
            if args.json:
                print(json.dumps(result, indent=2, ensure_ascii=False))
            else:
                for entry in result["sources"]:
                    print(f"{entry['component']} · {entry['version'] or 'version non déclarée'} · "
                          + ("source + port" if entry["port_command"] else "source seule")
                          + f"\n  {entry['url']}")
                print("Catalogue local de recettes ; aucune connexion, aucun téléchargement.")
            return
        if not args.component or args.archive is None or args.json:
            raise ValueError("Composant et --archive requis ; --json est réservé au catalogue --list")
        print(source(args.component, args.archive, args.download))
    except (OSError, ValueError, URLError, KeyError, TypeError) as error:
        parser.exit(1, f"Source refusée : {error}\n")


if __name__ == "__main__":
    main()
