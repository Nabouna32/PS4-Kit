#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Attester les racines explicites du profil FFmpeg riche, sans substitution."""
import argparse
import os
import subprocess
import copy
import json
from pathlib import Path
import re
import runpy

ROOT = Path(__file__).resolve().parents[1]
P = runpy.run_path(str(ROOT / "scripts/promote-provider.py"))
SDK = runpy.run_path(str(Path(__file__).with_name("verify-orbis-sdk.py")))
ADDITIVE = runpy.run_path(str(Path(__file__).with_name("verify-sdk-additive.py")))


def resolve_roots(mode, sdk, roots, lock_path, *, compatible=False, provider=None, package_manifest=None):
    sdk = sdk.absolute()
    if sdk.resolve() != sdk:
        raise ValueError("SDK FFmpeg redirigé")
    lock = lock_path if isinstance(lock_path, dict) else json.loads(lock_path.read_text())
    identity = lock["sdk_manifest_sha256"]
    if (lock["schema_version"] != 1 or lock["profile"] != "rich" or
            mode not in lock["providers"]):
        raise ValueError("Profil SDK FFmpeg riche différent")
    actual = P["digest"](sdk / "sdk-manifest.json")
    if compatible:
        ADDITIVE["verify_provider_sdk"](sdk, identity, SDK["verify"],
                                        ROOT / "toolchain/sdk-provider-additions.json", provider=provider,
                                        package_manifest=package_manifest)
    else:
        SDK["verify"](sdk, expect_manifest_sha256=identity)
    expected = lock["providers"][mode]
    if roots.keys() != expected.keys():
        raise ValueError("Ensemble de fournisseurs FFmpeg riche différent")
    result, inputs = {}, []
    for name, path in sorted(roots.items()):
        p = Path(path)
        if not p.is_absolute() or p.resolve(strict=True) != p or not re.fullmatch(r"/[A-Za-z0-9._/-]+", str(p)):
            raise ValueError(f"Chemin de fournisseur incompatible : {name}")
        if name == "zlib" and mode != "host":
            if p != sdk or expected[name] != identity:
                raise ValueError("zlib cible doit être celle du SDK exact")
        else:
            rel = f"share/{name}-artifacts.sha256"
            inventory = P["verified_inventory"](p, {rel: expected[name]})
            inputs.extend(str(p / f) for f in inventory)
        result[name] = p
    if P["digest"](sdk / "sdk-manifest.json") != actual:
        raise ValueError("SDK FFmpeg modifié pendant la qualification")
    return result, inputs


def sdk_payload_unchanged(sdk, baseline, actual):
    if actual == baseline:
        return True
    historical = Path.home()/".cache/ps4-kit/sdk-manifests"/(baseline+".json")
    if not historical.is_file() or historical.resolve() != historical or P["digest"](historical) != baseline:
        return False
    before = json.loads(historical.read_text())
    after = json.loads((sdk/"sdk-manifest.json").read_text())
    return dict(before, kit_commit=after["kit_commit"]) == after


def verify_current_provider(sdk, mode, root, fingerprint):
    family = root.relative_to(sdk.parent).parts[0].removeprefix("ps4-kit-")
    result = json.loads(subprocess.check_output(
        [str(ROOT/"ps4-kit"), "info", str(sdk), "--provider", family, "--json",
         "--pkg-config-args", mode, "--expect-manifest-sha256", P["digest"](sdk/"sdk-manifest.json")],
        text=True, timeout=120))
    # pkg-config-args already rejects unqualified target packages. Some
    # explicitly qualified families lack a historical marker; a successful
    # command positively attests their closure without inventing that marker.
    selected = [entry for entry in result["packages"] if entry["family"] == family
                and entry["profile"] in (mode, "common")
                and entry["manifest_sha256"] == fingerprint
                and entry["sdk_identity"] in ("matches", "additive", "relink_required", "not_recorded")]
    if (len(selected) != 1 or str(root/"lib/pkgconfig") not in result["search_dirs"]
            or result["sdk_manifest_sha256"] != P["digest"](sdk/"sdk-manifest.json")):
        raise ValueError(f"Fournisseur {family} non attesté pour ce SDK")


def construction_contract(sdk, baseline, roots_by_mode, qualify=verify_current_provider):
    """Generate an exact receipt of the actual verified construction closure."""
    actual = P["digest"](sdk/"sdk-manifest.json")
    SDK["verify"](sdk, expect_manifest_sha256=actual)
    if baseline["schema_version"] != 1 or baseline["profile"] != "rich" or set(roots_by_mode) != set(baseline["providers"]):
        raise ValueError("Contrat de construction FFmpeg différent")
    same_sdk = sdk_payload_unchanged(sdk, baseline["sdk_manifest_sha256"], actual)
    contract = copy.deepcopy(baseline)
    contract["sdk_manifest_sha256"] = actual
    for mode, roots in roots_by_mode.items():
        expected = baseline["providers"][mode]
        if mode not in ("debug", "release") or roots.keys() != expected.keys():
            raise ValueError("Fermeture de construction FFmpeg différente")
        for name, value in roots.items():
            root = Path(value)
            if not root.is_absolute() or root.resolve(strict=True) != root:
                raise ValueError(f"Racine FFmpeg redirigée : {name}")
            if name == "zlib":
                if root != sdk or expected[name] != baseline["sdk_manifest_sha256"]:
                    raise ValueError("zlib cible différente du SDK")
                fingerprint = actual
            else:
                marker = "share/"+name+"-artifacts.sha256"
                fingerprint = P["digest"](root/marker)
                P["verified_inventory"](root, {marker:fingerprint})
                if not same_sdk or fingerprint != expected[name]:
                    qualify(sdk, mode, root, fingerprint)
            contract["providers"][mode][name] = fingerprint
    return contract


def resolve(mode, sdk, spec, lock_path):
    return resolve_roots(mode, sdk, json.loads(spec.read_text()), lock_path)[0]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mode", choices=("host", "debug", "release"))
    parser.add_argument("sdk", type=Path)
    parser.add_argument("spec", type=Path)
    args = parser.parse_args()
    lock = Path(__file__).with_name("ffmpeg-rich.lock.json" if args.mode == "host"
                                    else "ffmpeg-rich-target.lock.json")
    try:
        if args.mode != "host" and os.environ.get("PS4_KIT_FFMPEG_TARGET_LOCK"):
            supplied = Path(os.environ["PS4_KIT_FFMPEG_TARGET_LOCK"])
            if not supplied.is_absolute() or supplied.resolve() != supplied or not supplied.is_file():
                raise ValueError("Reçu de construction FFmpeg invalide")
            baseline = json.loads(lock.read_text())
            provider = runpy.run_path(str(Path(__file__).with_name("ffmpeg-rich-active-provider.py")))
            roots = {mode:provider["roots_for"](args.sdk,mode) for mode in baseline["providers"]}
            generated = construction_contract(args.sdk, baseline, roots)
            if json.loads(supplied.read_text()) != generated:
                raise ValueError("Reçu de construction FFmpeg différent des fournisseurs actifs")
            lock = supplied
        for name, path in resolve(args.mode, args.sdk, args.spec, lock).items():
            print(name, path)
    except (OSError, KeyError, TypeError, ValueError) as error:
        parser.exit(1, f"Fermeture FFmpeg riche refusée : {error}\n")
