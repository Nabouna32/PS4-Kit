#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Introduire un chemin actif pour un paquet historique déjà attesté, sans rebuild."""
import argparse
import json
import os
from pathlib import Path
import re
import runpy
import shutil
import subprocess
import tempfile

KIT = Path(__file__).resolve().parents[1]
P = runpy.run_path(str(KIT / "scripts/promote-provider.py"))
require = P["require"]


def parse_notes(values):
    notes = {}
    for value in values:
        name, sep, fingerprint = value.partition("=")
        require(sep and re.fullmatch(r"(?:[a-z0-9][a-z0-9-]*\.log|provenance\.txt)", name)
                and P["HEX"].fullmatch(fingerprint) and name not in notes,
                "Note historique non canonique")
        notes[name] = fingerprint
    return notes


def split_host_source(source, specs):
    """Ancienne racine hôte adressée par le SHA du manifeste, jamais par un chemin libre."""
    profiles = {}
    manifest_names = set()
    for name, fingerprint in specs.items():
        match = re.fullmatch(r"(host|debug|release)/share/([a-z0-9][a-z0-9-]*-artifacts\.sha256)", name)
        require(match and P["HEX"].fullmatch(fingerprint) and match[1] not in profiles,
                "Fermeture hôte séparée non canonique")
        profiles[match[1]] = (name, fingerprint)
        manifest_names.add(match[2])
    require(set(profiles) == {"host", "debug", "release"} and len(manifest_names) == 1,
            "H/D/R du même fournisseur requis pour racine hôte séparée")
    name, fingerprint = profiles["host"]
    host = source.parent / fingerprint
    require(host != source and host.resolve() == host and host.is_dir()
            and host.stat().st_dev == source.parent.stat().st_dev,
            "Racine hôte historique absente, redirigée ou volume distinct")
    return host, {name: fingerprint}


def legacy_inventory(source, specs, notes, common_root=False, split_host=False):
    if split_host:
        require(not common_root, "Racines common et hôte séparée incompatibles")
        host, host_specs = split_host_source(source, specs)
        targets = {name: digest for name, digest in specs.items() if name not in host_specs}
        inventory = legacy_inventory(source, targets, notes)
        host_inventory = P["verified_inventory"](host, host_specs)
        marker = next(iter(host_specs)).replace("-artifacts.sha256", "-profile")
        require(marker in host_inventory and (host / marker).read_text().strip() == "host",
                "Marqueur du profil hôte historique absent ou différent")
        require(not inventory.keys() & host_inventory.keys(), "Fermetures historiques superposées")
        return {**inventory, **host_inventory}
    if common_root:
        # Vieille recette header-only : le manifeste est directement à
        # la racine du dossier SHA, pas dans un profil. Déplacement
        # physique explicite sans modifier les données ni le manifeste.
        require(not notes and len(specs) == 1, "Racine common incompatible avec notes ou profils multiples")
        name, fingerprint = next(iter(specs.items()))
        require(re.fullmatch(r"common/share/[a-z0-9][a-z0-9-]*-artifacts.sha256", name),
                "Racine historique common invalide")
        relative = name.removeprefix("common/")
        inventory = P["verified_inventory"](source, {relative: fingerprint})
        P["verify_header_only"](source, source, relative, inventory)
        return {"common/" + key: digest for key, digest in inventory.items()}
    if not notes:
        return P["verified_inventory"](source, specs)
    # Les notes explicites sont des preuves historiques conservées sur place,
    # pas des artefacts d'un paquet. Vérifier chaque fermeture complète et
    # refuser toutes les entrées supplémentaires, y compris au niveau racine.
    require(parse_notes([f"{k}={v}" for k, v in notes.items()]) == notes,
            "Notes historiques non canoniques")
    profiles = {}
    for name, fingerprint in specs.items():
        profile, relative = name.split("/", 1)
        require(profile in ("host", "debug", "release"),
                "Disposition avec notes incompatible")
        profiles.setdefault(profile, {})[relative] = fingerprint
    inventory = {}
    for profile, entries in profiles.items():
        verified = P["verified_inventory"](source / profile, entries)
        inventory.update({f"{profile}/{name}": fingerprint for name, fingerprint in verified.items()})
    for name, fingerprint in notes.items():
        require(P["digest"](source / name) == fingerprint, "Note historique divergente")
    require(P["files"](source) == inventory.keys() | notes.keys(),
            "Inventaire historique non attesté")
    return inventory


def source_member(source, name, common_root, host_source=None):
    if host_source is not None and name.startswith("host/"):
        return host_source / name
    return source / (name.removeprefix('common/') if common_root else name)


def plan(family, revision, specs, notes=None, common_root=False, split_host=False):
    require(family.is_absolute() and family.is_dir() and family.resolve() == family
            and re.fullmatch(r"ps4-kit-[a-z0-9][a-z0-9-]*", family.name),
            "Racine de fournisseur non canonique")
    require(re.fullmatch(r"[a-f0-9]{40}", revision), "Commit historique invalide")
    require(not any(P["present"](family / name) for name in ("active", "candidate")),
            "Un fournisseur actif ou un candidat existe déjà")
    source = family / revision
    notes = {} if notes is None else notes
    inventory = legacy_inventory(source, specs, notes, common_root, split_host)
    host_source = split_host_source(source, specs)[0] if split_host else None
    require(source.stat().st_dev == family.stat().st_dev, "Volume source différent")
    return {"family": str(family), "source": str(source), "revision": revision,
            "incoming": specs, "retained_notes": notes, "legacy_common_root": common_root,
            "legacy_split_host": split_host, "host_source": str(host_source) if host_source else None,
            "files": len(inventory),
            "logical_bytes": sum(source_member(source, name, common_root, host_source).stat().st_size
                                 for name in inventory)}


def promote(expected):
    family = Path(expected["family"])
    specs = expected["incoming"]
    common_root = expected["legacy_common_root"]
    split_host = expected["legacy_split_host"]
    host_source = Path(expected["host_source"]) if split_host else None
    require(plan(family, expected["revision"], specs, expected["retained_notes"], common_root,
                 split_host) == expected, "Source ou plan modifié")
    source = Path(expected["source"])
    inventory = legacy_inventory(source, specs, expected["retained_notes"], common_root, split_host)
    # La transaction n'altère jamais la source historique. Les preuves exactes
    # restent utilisables par les consommateurs qui référencent encore ce chemin.
    with tempfile.TemporaryDirectory(prefix=".layout-", dir=family) as work:
        staging = Path(work) / "tree"
        staging.mkdir()
        for name in sorted(inventory):
            src, dst = source_member(source, name, common_root, host_source), staging / name
            require(src.resolve() == src and not src.is_symlink(), "Source redirigée")
            dst.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(src, dst, follow_symlinks=False)
        require(P["verified_inventory"](staging, specs) == inventory, "Copie divergente")
        require(plan(family, expected["revision"], specs, expected["retained_notes"], common_root, split_host) == expected, "Source ou plan modifié")
        staging.rename(family / "candidate")
    result = P["apply"](P["inspect"](family, specs, None))
    require(legacy_inventory(source, specs, expected["retained_notes"], common_root, split_host) == inventory, "Source historique modifiée")
    return dict(result, source_revision=expected["revision"], source_preserved=True,
                logical_bytes=expected["logical_bytes"])


def verify_squash_record(record, revision, ancestor):
    head = record["headRefOid"]
    accepted = record["mergeCommit"]["oid"]
    require(record["state"] == "MERGED" and record["baseRefName"] == "main"
            and all(re.fullmatch(r"[a-f0-9]{40}", value) for value in (head, accepted)),
            "Fusion historique non attestée")
    require(ancestor(revision, head) and ancestor(accepted, "HEAD"),
            "Fabrication hors PR fusionnée ou fusion absente de main")


def verify_source_history(revision, merged_pr):
    def ancestor(first, second):
        result = subprocess.run(["git", "merge-base", "--is-ancestor", first, second],
                                cwd=KIT, check=False)
        require(result.returncode in (0, 1), "Historique Git non vérifiable")
        return result.returncode == 0
    if merged_pr is None:
        require(ancestor(revision, "HEAD"), "Commit historique hors main : PR fusionnée requise")
        return
    require(merged_pr > 0, "Numéro de PR historique invalide")
    record = json.loads(subprocess.check_output(
        ["gh", "pr", "view", str(merged_pr), "--json", "state,baseRefName,headRefOid,mergeCommit"],
        cwd=KIT, text=True, timeout=30))
    verify_squash_record(record, revision, ancestor)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--family", type=Path, required=True)
    parser.add_argument("--source-build", required=True, metavar="COMMIT")
    parser.add_argument("--incoming", action="append", required=True, metavar="MANIFEST=SHA256")
    parser.add_argument("--merged-pr", type=int, help="PR historique fusionnée en squash si nécessaire")
    parser.add_argument("--retained-note", action="append", default=[], metavar="NOM=SHA256")
    parser.add_argument("--legacy-common-root", action="store_true",
                        help="Source header-only historique directement à la racine du SHA")
    parser.add_argument("--legacy-split-host", action="store_true",
                        help="Profil hôte historique dans le SHA256 de son manifeste, D/R dans le commit")
    parser.add_argument("--apply", action="store_true")
    args = parser.parse_args()
    try:
        specs = P["parse_specs"](args.incoming)
        expected = plan(args.family, args.source_build, specs, parse_notes(args.retained_note),
                        args.legacy_common_root, args.legacy_split_host)
        verify_source_history(args.source_build, args.merged_pr)
        if args.apply:
            require(os.environ.get("PS4_KIT_DISK_GUARD") in (None, "required"),
                    "Mode d'admission invalide")
            os.environ["PS4_KIT_DISK_GUARD"] = "required"
            admit = runpy.run_path(str(KIT / "scripts/disk_guard.py"))["admit_build"]
            sources = [Path(expected["source"])]
            if expected["host_source"]:
                sources.append(Path(expected["host_source"]))
            admit(args.family, expected["logical_bytes"], tuple(sources))
            P["SDK"]["repo_main"]()
            result = promote(expected)
        else:
            result = dict(expected, status="PLAN_READ_ONLY")
        print(json.dumps(dict(result, merged_pr=args.merged_pr), indent=2))
    except (OSError, ValueError, TypeError, KeyError, subprocess.SubprocessError) as error:
        parser.exit(1, f"Disposition fournisseur refusée : {error}\n")


if __name__ == "__main__":
    main()
