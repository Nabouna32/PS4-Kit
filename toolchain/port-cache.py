#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Rebuild an owned standard provider candidate only when build inputs change."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import runpy
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
# A closed recipe graph: no implicit global Kit revision in a cache key.
RECIPES = {"libmodplug": ("libmodplug.lock.json", "build-libmodplug.sh",
                          "qualify-libmodplug.py", "test-libmodplug.c",
                          "ModPlugConfig.cmake")}


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def checked_file(path):
    if path.resolve() != path or not path.is_file() or path.is_symlink():
        raise ValueError(f"Fichier absent ou redirigé : {path}")
    return digest(path)


def key(provider, sdk, archive):
    files = ["orbis-runtime.lock", "qualify-static-provider.py", "port-qualify.py",
             "port-cache.py", "verify-orbis-sdk.py", *RECIPES[provider]]
    # The existing target recipe still requires its qualified SDK. Never
    # rewrite the identity of an existing package to make it appear current.
    lock = json.loads((ROOT / "toolchain" / f"{provider}.lock.json").read_text())
    identity = checked_file(sdk / "sdk-manifest.json")
    if identity != lock["sdk_manifest_sha256"]:
        raise ValueError("SDK cible non qualifié pour cette recette standard")
    if checked_file(archive) != lock["sha256"]:
        raise ValueError("Archive source différente")
    return {"sdk": identity, "source": lock["sha256"],
            "recipe": {f: checked_file(ROOT / "toolchain" / f) for f in files}}


def fingerprint(provider, candidate):
    inspector = runpy.run_path(str(ROOT / "scripts/promote-provider.py"))
    specs = {f"{mode}/share/{provider}-artifacts.sha256": checked_file(
        candidate / f"{mode}/share/{provider}-artifacts.sha256") for mode in ("debug", "release")}
    inspector["verify"](candidate, specs)
    return specs


def identity(path):
    st = path.stat()
    return [st.st_dev, st.st_ino]


def refresh(output, inputs, build, inventory, exchange):
    """Only replace candidates built by this cache, retaining them on failure."""
    if output.name != "candidate" or output.resolve() != output or not output.parent.is_dir():
        raise ValueError("Candidat de fournisseur canonique requis")
    receipt = output.parent / ".port-cache.json"
    if receipt.is_symlink() or output.is_symlink():
        raise ValueError("Cache redirigé")
    previous = None
    if output.exists():
        if not receipt.is_file() or not output.is_dir():
            raise ValueError("Candidat existant non géré : conservé")
        previous = json.loads(receipt.read_text())
        if previous.get("identity") != identity(output) or previous.get("artifacts") != inventory(output):
            raise ValueError("Candidat existant modifié : conservé")
        if previous.get("inputs") == inputs:
            return "REUSED"
    elif receipt.exists():
        # A successful promotion can move our candidate to active. Do not
        # rebuild it or require deletion of its receipt when still current.
        promoted = json.loads(receipt.read_text())
        active = output.parent / "active"
        if (not active.is_dir() or active.is_symlink() or
                promoted.get("identity") != identity(active) or
                promoted.get("artifacts") != inventory(active)):
            raise ValueError("Reçu sans candidat ni fournisseur actif correspondant")
        if promoted.get("inputs") == inputs:
            return "REUSED_ACTIVE"
    with tempfile.TemporaryDirectory(prefix=".port-build-", dir=output.parent) as temp:
        staged = Path(temp) / "candidate"
        build(staged)
        state = {"identity": identity(staged), "inputs": inputs, "artifacts": inventory(staged)}
        if previous is not None:
            if identity(output) != previous["identity"] or inventory(output) != previous["artifacts"]:
                raise ValueError("Candidat changé pendant le build : conservé")
        elif output.exists() or output.is_symlink():
            raise ValueError("Candidat apparu pendant le build : conservé")
        marker = Path(temp) / "receipt.json"
        marker.write_text(json.dumps(state, sort_keys=True, indent=2) + "\n")
        try:
            exchange(output, staged, previous is not None)
            marker.replace(receipt)
        except OSError:
            # If renaming succeeded but writing the receipt failed, restore
            # the previous candidate rather than retiring it on scope exit.
            if output.exists() and identity(output) == state["identity"]:
                if previous is not None:
                    exchange(output, staged, True)
                else:
                    exchange(staged, output, False)
            raise
    return "REBUILT"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("provider", choices=RECIPES)
    parser.add_argument("sdk", type=Path)
    parser.add_argument("archive", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    sdk, archive, output = (p.absolute() for p in (args.sdk, args.archive, args.output))
    if output.parent != sdk.parent / ("ps4-kit-" + args.provider):
        parser.error("Candidat dans la famille active du Kit requis")
    try:
        # The public entry point supplies the existing shared disk guard.
        guard = runpy.run_path(str(ROOT / "scripts/disk_guard.py"))
        if guard["TOKEN"] not in os.environ:
            raise ValueError("Admission du build requise : utiliser ps4-kit port --ensure")
        guard["admit"](output.parent, 1000000000, 5 * guard["GB"], (output,))
        promotion = runpy.run_path(str(ROOT / "scripts/promote-provider.py"))
        if promotion["receipt"](output.parent) is not None:
            raise ValueError("Rollback de promotion existant : conserver le candidat")
        inputs = key(args.provider, sdk, archive)
        subprocess.run([sys.executable, "-B", str(ROOT / "toolchain/verify-orbis-sdk.py"),
                        "--output", str(sdk), "--expect-manifest-sha256", inputs["sdk"]], check=True)
        def build(stage):
            subprocess.run([sys.executable, "-B", str(ROOT / "toolchain" / f"qualify-{args.provider}.py"),
                            str(sdk), str(archive), str(stage)], check=True)
            if key(args.provider, sdk, archive) != inputs:
                raise ValueError("Entrées modifiées pendant le build")
        exchange = runpy.run_path(str(ROOT / "scripts/promote-sdk.py"))["exchange"]
        print(refresh(output, inputs, build, lambda p: fingerprint(args.provider, p), exchange))
    except (OSError, ValueError, KeyError, TypeError, subprocess.SubprocessError) as error:
        parser.exit(1, f"Rafraîchissement du candidat refusé : {error}\n")


if __name__ == "__main__":
    main()
