#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Inventaire local vérifié, sans compiler ni exécuter de code du SDK."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import runpy

VERIFY = runpy.run_path(str(Path(__file__).with_name("verify-orbis-sdk.py")))
CONFIG = "lib/cmake/PS4Kit/PS4KitConfig.cmake"


def sha(data):
    return hashlib.sha256(data).hexdigest()


def inspect(root, *, expected_manifest=None, expected_commit=None):
    root = root.absolute()
    if not root.is_dir() or root.resolve() != root:
        raise ValueError("Racine SDK absente ou redirigée")
    manifest = root / "sdk-manifest.json"
    if not manifest.is_file() or manifest.is_symlink():
        raise ValueError("Manifeste absent ou redirigé")
    raw = manifest.read_bytes()
    identity = sha(raw)
    if expected_manifest is not None and identity != VERIFY["expected_hex"](
        expected_manifest, 64, "SDK manifest SHA-256"
    ):
        raise ValueError("Empreinte manifeste inattendue")
    record = VERIFY["verify"](root, expect_manifest_sha256=identity,
                              expect_kit_commit=expected_commit)
    files = record["files"]
    targets = []
    if CONFIG in files:
        config = root / CONFIG
        if config.is_symlink() or config.resolve() != config:
            raise ValueError("Configuration CMake redirigée")
        content = config.read_bytes()
        if sha(content) != files[CONFIG]["sha256"]:
            raise ValueError("Configuration CMake modifiée")
        # Lire les déclarations de l'export, ne jamais exécuter ce fichier.
        targets = sorted(set(re.findall(
            r"(?m)^[ \t]*add_library\((PS4Kit::[A-Za-z0-9_+.-]+)[ \t]+[^\n]*\)[ \t]*$",
            content.decode("utf-8"))))
    if manifest.is_symlink() or manifest.read_bytes() != raw:
        raise ValueError("Manifeste modifié pendant la consultation")
    return {
        "schema_version": 1,
        "kit_commit": VERIFY["expected_hex"](record["kit_commit"], 40, "kit commit"),
        "manifest_sha256": identity,
        "runtime_lock_sha256": record.get("runtime_lock_sha256"),
        "mesa_tree": record.get("mesa_tree"),
        "wchar_bits": record.get("prepared_runtime", {}).get("wchar_bits"),
        "inventory_verified": True,
        "file_count": len(files),
        "public_headers": sorted(p for p in files if p.startswith("include/ps4-kit/")
                                 and not p.startswith("include/ps4-kit/private/")),
        "private_headers": sorted(p for p in files if p.startswith("include/ps4-kit/private/")),
        "static_archives": sorted(p for p in files if p.startswith("lib/") and p.endswith(".a")),
        "link_modules": sorted(p for p in files if p.startswith("lib/") and p.endswith(".so")),
        "cmake_targets_declared": targets,
        "capabilities": record.get("capabilities", {}).get("features", {}),
        "target_execution": "NOT_PERFORMED",
    }


def inspect_provider(sdk, family, sdk_identity):
    """Sélection stricte du préfixe actif, sans recherche de versions historiques."""
    if not re.fullmatch(r"[a-z0-9][a-z0-9-]*", family):
        raise ValueError("Nom de famille fournisseur invalide")
    active = sdk.absolute().parent / ("ps4-kit-" + family) / "active"
    if not active.is_dir() or active.resolve() != active:
        raise ValueError("Préfixe actif absent ou redirigé : " + family)
    api = runpy.run_path(str(Path(__file__).resolve().parents[1] / "scripts/promote-provider.py"))
    manifests = sorted(active.glob("*/**/share/*-artifacts.sha256"))
    specs = api["parse_specs"]([f"{p.relative_to(active).as_posix()}={api['digest'](p)}"
                                for p in manifests])
    inventory = api["verified_inventory"](active, specs)
    packages = []
    for name, fingerprint in sorted(specs.items()):
        manifest = active / name
        package = manifest.parent.parent
        label = manifest.name.removesuffix("-artifacts.sha256")
        lock = manifest.parent / (label + ".lock.json")
        marker = manifest.parent / "sdk-manifest.sha256"
        def recorded(path):
            relative = path.relative_to(active).as_posix()
            if relative not in inventory:
                return None
            if api["digest"](path) != inventory[relative]:
                raise ValueError("Métadonnée fournisseur modifiée")
            return path.read_text()
        lock_text, marker_text = recorded(lock), recorded(marker)
        version = json.loads(lock_text).get("version") if lock_text else None
        if version is not None and not isinstance(version, str):
            raise ValueError("Version fournisseur invalide")
        sdk_manifest = marker_text.strip() if marker_text else None
        if sdk_manifest is not None and not re.fullmatch(r"[0-9a-f]{64}", sdk_manifest):
            raise ValueError("Identité SDK fournisseur invalide")
        packages.append({
            "profile": Path(name).parts[0],
            "name": label,
            "package": package.relative_to(active).as_posix(),
            "version": version,
            "manifest_sha256": fingerprint,
            "sdk_manifest_sha256": sdk_manifest,
            "sdk_identity": ("not_recorded" if sdk_manifest is None else
                             "matches" if sdk_manifest == sdk_identity else "differs"),
        })
    return {"family": family, "inventory_verified": True,
            "file_count": len(inventory), "packages": packages,
            "target_execution": "NOT_PERFORMED"}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    parser.add_argument("--json", action="store_true", help="Inventaire JSON stable")
    parser.add_argument("--provider", action="append", default=[], metavar="FAMILLE",
                        help="Vérifier aussi un fournisseur actif facultatif ; répétable")
    VERIFY["add_pin_options"](parser)
    args = parser.parse_args()
    try:
        info = inspect(args.sdk, expected_manifest=args.expect_manifest_sha256,
                       expected_commit=args.expect_kit_commit)
        if len(set(args.provider)) != len(args.provider):
            raise ValueError("Famille fournisseur dupliquée")
        info["optional_providers"] = [inspect_provider(args.sdk, name, info["manifest_sha256"])
                                      for name in sorted(args.provider)]
        if args.json:
            print(json.dumps(info, indent=2, ensure_ascii=False))
        else:
            print(f"PS4 Kit {info['kit_commit']} — inventaire vérifié")
            print(f"Manifeste : {info['manifest_sha256']}")
            print(f"{info['file_count']} fichiers · {len(info['static_archives'])} archives statiques · "
                  f"{len(info['link_modules'])} modules de liaison")
            print("En-têtes Kit : " + ", ".join(info["public_headers"]))
            print("Cibles CMake déclarées : " + (", ".join(info["cmake_targets_declared"]) or "aucune"))
            for provider in info["optional_providers"]:
                print(f"Fournisseur actif {provider['family']} — {provider['file_count']} fichiers vérifiés")
                for package in provider["packages"]:
                    identity = {"matches":"SDK identique", "differs":"SDK différent, compatibilité à établir",
                                "not_recorded":"identité SDK non enregistrée"}[package["sdk_identity"]]
                    print(f"  {package['profile']} · {package['name']} {package['version'] or '(version non déclarée)'} · {identity}")
            print("Exécution matérielle : non effectuée. Utiliser --json pour l'inventaire complet.")
    except (OSError, KeyError, TypeError, ValueError) as error:
        parser.exit(1, f"Consultation SDK refusée : {error}\n")


if __name__ == "__main__":
    main()
