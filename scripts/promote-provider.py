#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Échanger les paquets attestés d'un fournisseur sans multiplier les préfixes."""
import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import runpy
import subprocess
import shutil
import tempfile

KIT = Path(__file__).resolve().parents[1]
SDK = runpy.run_path(str(KIT / "scripts/promote-sdk.py"))
require = SDK["require"]
HEX = re.compile(r"[0-9a-f]{64}")
MODES = {"host", "debug", "release", "common"}


def digest(path):
    require(path.is_file() and path.resolve() == path, f"Fichier redirigé ou absent : {path}")
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def canonical_rel(value):
    path = PurePosixPath(value)
    require(not path.is_absolute() and ".." not in path.parts
            and path.as_posix() == value and path.parts,
            f"Chemin de manifeste non canonique : {value}")
    return path


def parse_specs(specs):
    result = {}
    for specification in specs:
        name, sep, checksum = specification.partition("=")
        path = canonical_rel(name)
        require(sep and HEX.fullmatch(checksum) and name not in result
                and len(path.parts) >= 3 and path.parts[0] in MODES
                and path.parent.name == "share" and path.name.endswith("-artifacts.sha256"),
                f"Identité de paquet invalide : {specification}")
        result[name] = checksum
    require(result, "Au moins un manifeste attesté est requis")
    common_specs(result)
    return result


def common_specs(specs):
    common = [PurePosixPath(name) for name in specs if PurePosixPath(name).parts[0] == "common"]
    if common:
        require(len(common) == len(specs) == 1 and len(common[0].parts) == 3,
                "Un seul paquet header-only common, sans autre profil")


# Certains paquets utilisent les noms de métadonnées CMake/PC
# amont, distincts de leur label Kit. Liste fermée, uniquement du texte.
COMMON_METADATA = {
    "fast-float": {"FastFloatConfig.cmake", "FastFloatConfigVersion.cmake"},
    "nlohmann-json": {
        "lib/pkgconfig/nlohmann_json.pc",
        "share/cmake/nlohmann_json/nlohmann_jsonConfig.cmake",
        "share/cmake/nlohmann_json/nlohmann_jsonConfigVersion.cmake",
        "share/cmake/nlohmann_json/nlohmann_jsonTargets.cmake",
    },
    "utfcpp": {
        "lib/pkgconfig/utf8cpp.pc",
        "share/utf8cpp/cmake/utf8cppConfig.cmake",
        "share/utf8cpp/cmake/utf8cppConfigVersion.cmake",
        "share/utf8cpp/cmake/utf8cppTargets.cmake",
    },
}


def verify_header_only(directory, package, manifest_name, listed):
    label = Path(manifest_name).name.removesuffix("-artifacts.sha256")
    require(re.fullmatch(r"[a-z0-9][a-z0-9-]*", label), "Nom common invalide")
    marker = package / "share" / (label + "-profile")
    require(marker.relative_to(directory).as_posix() in listed
            and marker.read_text() == "header-only\n", "Profil header-only absent")
    header_count = 0
    for name in listed:
        path = directory / name
        relative = path.relative_to(package).as_posix()
        header = relative.startswith("include/") and path.suffix in (
            ".h", ".hpp", ".hxx", ".inl", ".ipp", ".tcc", ".inc")
        metadata = relative in (
            label + "Config.cmake", label + "ConfigVersion.cmake",
            "lib/pkgconfig/" + label + ".pc", "share/" + label + ".lock.json",
            "share/" + label + "-profile", "share/" + label + "-artifacts.sha256")
        metadata = metadata or relative in COMMON_METADATA.get(label, ())
        notice = relative.startswith(("licenses/" + label + "/", "share/licenses/" + label + "/"))
        require(header or metadata or notice, f"Fichier non header-only : {relative}")
        require(not path.stat().st_mode & 0o111, f"Fichier exécutable common : {relative}")
        data = path.read_bytes()
        require(bytes([0]) not in data, f"Fichier binaire common : {relative}")
        try:
            data.decode("utf-8")
        except UnicodeError as error:
            raise ValueError(f"Fichier non textuel common : {relative}") from error
        header_count += header
    require(header_count > 0, "Aucun en-tête common")


def verify_common(directory, manifest_name, listed):
    verify_header_only(directory, directory / "common", manifest_name, listed)


def files(directory):
    require(directory.is_dir() and directory.resolve() == directory,
            f"Répertoire de fournisseur absent ou redirigé : {directory}")
    result = set()
    for path in directory.rglob("*"):
        require(not path.is_symlink() and (path.is_dir() or path.is_file()),
                f"Entrée non régulière : {path}")
        if path.is_file():
            result.add(path.relative_to(directory).as_posix())
    return result


def verified_inventory(directory, specs):
    common_specs(specs)
    expected = {}
    for name, checksum in specs.items():
        manifest = directory / name
        require(digest(manifest) == checksum, f"Manifeste différent : {manifest}")
        package = manifest.parent.parent
        listed = {name: checksum}
        for line in manifest.read_text().splitlines():
            match = re.fullmatch(r"([0-9a-f]{64})  (?:\./)?(.+)", line)
            require(match is not None, f"Format SHA256 non accepté : {manifest}")
            content_sha, relative = match.groups()
            path = package / canonical_rel(relative)
            item = path.relative_to(directory).as_posix()
            require(item not in listed and path != manifest, f"Entrée dupliquée : {item}")
            require(digest(path) == content_sha, f"Artefact modifié : {path}")
            listed[item] = content_sha
        require(len(listed) > 1, f"Manifeste vide : {manifest}")
        if PurePosixPath(name).parts[0] == "common":
            verify_common(directory, name, listed)
        require(not (expected.keys() & listed.keys()), "Fermetures de paquets superposées")
        expected.update(listed)
    require(files(directory) == expected.keys(), f"Inventaire non attesté : {directory}")
    return expected


def verify(directory, specs):
    return len(verified_inventory(directory, specs))


def present(path):
    return path.exists() or path.is_symlink()


def inspect(family, incoming, current):
    require(family.is_absolute() and family.resolve() == family and family.is_dir()
            and re.fullmatch(r"ps4-kit-[a-z0-9][a-z0-9-]*", family.name),
            "Racine de fournisseur non canonique")
    active, candidate = family / "active", family / "candidate"
    incoming_count = verify(candidate, incoming)
    require(candidate.stat().st_dev == family.stat().st_dev, "Volume candidat distinct")
    if current is None:
        require(not present(active), "Fournisseur actif déjà présent")
        previous_count = 0
    else:
        require(active.stat().st_dev == candidate.stat().st_dev, "Volume actif distinct")
        previous_count = verify(active, current)
        require(incoming != current, "Manifestes identiques : aucune promotion")
        require(set(current) == set(incoming), "Le candidat doit conserver les mêmes profils et paquets pour permettre le rollback")
    return dict(active=str(active), candidate=str(candidate), incoming=incoming, current=current,
                incoming_files=incoming_count, current_files=previous_count)


def inspect_append_host(family, incoming, current):
    """Ajouter un profil hôte sans remplacer les cibles D/R validées."""
    require(family.is_absolute() and family.resolve() == family and family.is_dir()
            and re.fullmatch(r"ps4-kit-[a-z0-9][a-z0-9-]*", family.name),
            "Racine de fournisseur non canonique")
    active, candidate = family/"active", family/"candidate"
    require(current is not None and not present(active/"host") and receipt(family) is None,
            "Profil hôte déjà présent ou transaction en cours")
    def suffixes(specs, mode):
        return {key.split("/",1)[1] for key in specs if key.startswith(mode+"/")}
    host = suffixes(incoming, "host")
    require(host and len(host) == len(incoming)
            and suffixes(current,"debug") == suffixes(current,"release") == host
            and len(current) == 2*len(host),
            "Ajout hôte exige les mêmes paquets Debug/Release")
    require(candidate.stat().st_dev == active.stat().st_dev == family.stat().st_dev,
            "Volume de profil hôte distinct")
    old = verified_inventory(active,current)
    new = verified_inventory(candidate,incoming)
    require(not old.keys() & new.keys(), "Inventaires superposés")
    for key in incoming:
        marker = candidate/key.replace("-artifacts.sha256","-profile")
        require(marker.relative_to(candidate).as_posix() in new and marker.read_text().strip() == "host",
                "Marqueur hôte absent ou différent")
    return dict(active=str(active),candidate=str(candidate),incoming=incoming,current=current,
                incoming_files=len(new),current_files=len(old))


def apply_append_host(plan):
    active,candidate = Path(plan["active"]),Path(plan["candidate"])
    require(inspect_append_host(active.parent,plan["incoming"],plan["current"]) == plan,
            "Plan d'ajout hôte périmé")
    (candidate/"host").rename(active/"host")
    try:
        verify(active,{**plan["current"],**plan["incoming"]})
        candidate.rmdir()
    except (OSError,ValueError):
        (active/"host").rename(candidate/"host")
        raise
    return dict(plan,status="HOST_ADDED_TARGETS_UNCHANGED",rollback=None)


def receipt_path(family):
    return family / ".provider-transition.json"


def receipt(family):
    require(family.is_absolute() and family.resolve() == family and family.is_dir()
            and re.fullmatch(r"ps4-kit-[a-z0-9][a-z0-9-]*", family.name),
            "Racine de fournisseur non canonique")
    path = receipt_path(family)
    if not present(path):
        return None
    digest(path)
    data = json.loads(path.read_text())
    require(data.get("schema_version") == 1 and data.get("family") == str(family),
            "Reçu de fournisseur inconnu")
    for key in ("active", "previous"):
        require(isinstance(data.get(key), dict), "Manifestes du reçu absents")
        parse_specs([f"{name}={value}" for name, value in data[key].items()])
    require(set(data["active"]) == set(data["previous"]) and data["active"] != data["previous"]
            and all(type(data.get(key)) is int and data[key] > 0
                    for key in ("active_inode", "candidate_inode")), "Identité du reçu invalide")
    return data


def write_receipt(family, result):
    path = receipt_path(family)
    require(path.resolve() == path, "Reçu de fournisseur redirigé")
    with tempfile.NamedTemporaryFile(mode="w", dir=family, delete=False) as out:
        json.dump(result, out, sort_keys=True)
        out.write("\n")
        out.flush()
        os.fsync(out.fileno())
        temporary = Path(out.name)
    try:
        temporary.replace(path)
        fd = os.open(family, os.O_RDONLY | os.O_DIRECTORY)
        try:
            os.fsync(fd)
        finally:
            os.close(fd)
    finally:
        if temporary.exists():
            temporary.unlink()


def rollback_identity(plan):
    active, candidate = Path(plan["active"]), Path(plan["candidate"])
    return dict(schema_version=1, family=str(active.parent), active=plan["incoming"],
                previous=plan["current"], active_inode=active.stat().st_ino,
                candidate_inode=candidate.stat().st_ino)


def apply(plan):
    active = Path(plan["active"])
    # Refaire le contrôle complet avant le renommage, sous le garde commun.
    require(inspect(active.parent, plan["incoming"], plan["current"]) == plan,
            "Plan périmé")
    candidate = Path(plan["candidate"])
    previous_receipt = receipt(active.parent)
    if previous_receipt is not None:
        # Seul l'échange inverse de la transaction connue est admis.
        require(plan["current"] == previous_receipt["active"]
                and plan["incoming"] == previous_receipt["previous"]
                and active.stat().st_ino == previous_receipt["active_inode"]
                and candidate.stat().st_ino == previous_receipt["candidate_inode"],
                "Transaction de fournisseur précédente non résolue")
    dates = {}
    if plan["current"] is not None:
        previous = verified_inventory(active, plan["current"])
        incoming = verified_inventory(candidate, plan["incoming"])
        dates = SDK["TIMES"]["synchronize"](active, candidate, previous, incoming)
    SDK["exchange"](active, candidate, plan["current"] is not None)
    verify(active, plan["incoming"])
    if plan["current"] is not None:
        verify(candidate, plan["current"])
        write_receipt(active.parent, rollback_identity(plan))
    return dict(plan, status="PROMOTED_NOT_CONSUMER_VALIDATED",
                rollback=str(candidate) if plan["current"] is not None else None, **dates)


def retirement_plan(family, selected, linked, references):
    """Le consommateur fournit son verrou et ses preuves de liaison vérifiés.

    Aucune découverte de générations historiques : seul le rollback identifié
    par l'échange précédent est candidat au retrait.
    """
    transaction = receipt(family)
    if transaction is None:
        return None
    active, candidate = family/"active", family/"candidate"
    current, previous = transaction["active"], transaction["previous"]
    require(active.stat().st_ino == transaction["active_inode"]
            and candidate.stat().st_ino == transaction["candidate_inode"],
            "Fournisseur remplacé depuis la promotion")
    require(active.stat().st_dev == candidate.stat().st_dev == family.stat().st_dev,
            "Volume du rollback différent")
    # Les profils inchangés ne constituent pas une ancienne dépendance.
    changed = {key: value for key, value in current.items() if previous.get(key) != value}
    removed = {previous[key] for key in changed} - set(current.values())
    if not set(current.values()) <= set(selected):
        return None
    # Une preuve réelle de consommation par sous-paquet changé est obligatoire.
    packages = {key.split("/", 1)[1] for key in changed}
    if not all(any(key.split("/", 1)[1] == package and value in linked
                   for key, value in changed.items()) for package in packages):
        return None
    if any(str(candidate) in ref or any(value in ref for value in removed) for ref in references):
        return None
    verify(active, current)
    count = verify(candidate, previous)
    # Certains contrats transitifs épinglent les archives plutôt que le manifeste.
    def artifact_hashes(root, specs):
        return {line.split(" ", 1)[0] for name in specs
                for line in (root/name).read_text().splitlines()}
    obsolete = artifact_hashes(candidate, previous) - artifact_hashes(active, current)
    if any(any(value in ref for value in obsolete) for ref in references):
        return None
    return dict(transaction=transaction, files=count)


def retire(family, selected, linked, references, *, apply=False):
    """Plan par défaut ; l'adaptateur doit conserver ses verrous consommateur."""
    if apply:
        require(os.environ.get("PS4_KIT_DISK_FD"), "Garde de volume héritée requise")
        guard = runpy.run_path(str(KIT/"scripts/disk_guard.py"))
        guard["acquire"](guard["volume"](family)[1])
    plan = retirement_plan(family, selected, linked, references)
    if plan is None or not apply:
        return plan
    SDK["repo_main"]()
    require(shutil.rmtree.avoids_symlink_attacks, "Suppression sécurisée indisponible")
    candidate = family/"candidate"
    require(candidate.stat().st_ino == plan["transaction"]["candidate_inode"],
            "Rollback remplacé après plan")
    shutil.rmtree(candidate)
    receipt_path(family).unlink()
    return dict(plan, status="RETIRED")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--family", type=Path, required=True)
    parser.add_argument("--incoming", action="append", required=True, metavar="MANIFEST=SHA256")
    parser.add_argument("--current", action="append", required=True, metavar="MANIFEST=SHA256|absent")
    parser.add_argument("--apply", action="store_true")
    parser.add_argument("--append-host", action="store_true", help="Ajouter uniquement un profil hôte absent, D/R inchangés")
    args = parser.parse_args()
    try:
        incoming = parse_specs(args.incoming)
        current = None if args.current == ["absent"] else parse_specs(args.current)
        if args.apply:
            require(os.environ.get("PS4_KIT_DISK_GUARD") in (None, "required"),
                    "Mode d'admission invalide")
            os.environ["PS4_KIT_DISK_GUARD"] = "required"
            admit = runpy.run_path(str(KIT / "scripts/disk_guard.py"))["admit_build"]
            admit(args.family, 1, (args.family / "candidate",))
            # Les preuves et recettes doivent déjà être intégrées sur Kit main.
            SDK["repo_main"]()
        plan = (inspect_append_host if args.append_host else inspect)(args.family, incoming, current)
        mutate = apply_append_host if args.append_host else apply
        print(json.dumps(mutate(plan) if args.apply else dict(plan, status="PLAN_READ_ONLY"), indent=2))
    except (OSError, ValueError, TypeError, KeyError, subprocess.SubprocessError) as error:
        parser.exit(1, f"Promotion fournisseur refusée : {error}\n")


if __name__ == "__main__":
    main()
