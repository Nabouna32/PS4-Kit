#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Attester les fournisseurs depuis un instantané temporaire du main du Kit."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys
import tarfile
import tempfile


def canonical(path):
    path = Path(path).absolute()
    if not path.is_dir() or path.resolve() != path:
        raise ValueError(f"Répertoire absent ou redirigé : {path}")
    return path


def git(source, *arguments):
    return subprocess.check_output(["git", "-C", str(source), *arguments], text=True, timeout=30).strip()


def manifest_hash(sdk):
    manifest = sdk / "sdk-manifest.json"
    if not manifest.is_file() or manifest.is_symlink() or manifest.resolve() != manifest:
        raise ValueError("Manifeste absent ou redirigé")
    return hashlib.sha256(manifest.read_bytes()).hexdigest()


def provider_info(source, sdk, providers, mode, expected):
    source, sdk = canonical(source), canonical(sdk)
    if git(source, "rev-parse", "--show-toplevel") != str(source):
        raise ValueError("Le chemin source Kit ne désigne pas la racine du dépôt")
    ref = git(source, "rev-parse", "--verify", "origin/main^{commit}")
    if not re.fullmatch(r"[a-f0-9]{40}", ref):
        raise ValueError("Référence main Kit invalide")
    if mode not in ("debug", "release") or not providers or not re.fullmatch(r"[a-f0-9]{64}", expected):
        raise ValueError("Paramètres d'attestation invalides")
    if manifest_hash(sdk) != expected:
        raise ValueError("Manifeste SDK différent avant attestation")
    # Always execute tracked code from the exact object, never scripts from
    # a mutable checkout. Temporary archive is not another Git worktree.
    with tempfile.TemporaryDirectory(prefix="ps4-kit-provider-info-") as work:
        root = Path(work)
        archive = root / "main.tar"
        subprocess.run(["git", "-C", str(source), "archive", "--format=tar",
                        "--output", str(archive), ref], check=True, timeout=60)
        snapshot = root / "source"
        snapshot.mkdir()
        with tarfile.open(archive) as tf:
            if tf.pax_headers.get("comment") != ref:
                raise ValueError("Identité de l'archive Git différente")
            members = tf.getmembers()
            if any(not (entry.isfile() or entry.isdir()) for entry in members):
                raise ValueError("Archive source avec entrée non régulière")
            tf.extractall(snapshot, members=members, filter="data")
        command = snapshot / "ps4-kit"
        if not command.is_file() or command.is_symlink():
            raise ValueError("Commande Kit attestée absente")
        args = [str(command), "info", str(sdk)]
        for family in providers:
            args.extend(["--provider", family])
        args.extend(["--pkg-config-args", mode, "--json", "--expect-manifest-sha256", expected])
        output = json.loads(subprocess.check_output(args, cwd=snapshot, text=True, timeout=180))
    if git(source, "rev-parse", "--verify", "origin/main^{commit}") != ref:
        raise ValueError("Référence Kit main modifiée pendant l'attestation")
    if manifest_hash(sdk) != expected or output.get("sdk_manifest_sha256") != expected:
        raise ValueError("Manifeste SDK modifié pendant l'attestation")
    if output.get("mode") != mode or output.get("schema_version") != 1:
        raise ValueError("Rapport des fournisseurs inattendu")
    return output


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, required=True)
    parser.add_argument("--sdk", type=Path, required=True)
    parser.add_argument("--provider", action="append", required=True)
    parser.add_argument("--mode", choices=("debug", "release"), required=True)
    parser.add_argument("--expect-manifest-sha256", required=True)
    args = parser.parse_args()
    try:
        report = provider_info(args.source, args.sdk, args.provider, args.mode, args.expect_manifest_sha256)
    except (OSError, ValueError, tarfile.TarError, subprocess.SubprocessError) as error:
        print(f"Attestation des fournisseurs impossible : {error}", file=sys.stderr)
        return 2
    print(json.dumps(report, sort_keys=True, ensure_ascii=False))
    return 0


if __name__ == "__main__":
    sys.exit(main())
