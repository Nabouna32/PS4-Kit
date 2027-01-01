#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Planifier ou promouvoir atomiquement un export qualifié vers le chemin stable."""
import argparse
import ctypes
import hashlib
import json
import os
from pathlib import Path
import re
import runpy
import subprocess
import sys

KIT = Path(__file__).resolve().parents[1]
VERIFY = runpy.run_path(str(KIT / "toolchain/verify-orbis-sdk.py"))["verify"]
TIMES = runpy.run_path(str(KIT / "scripts/promotion-times.py"))


def require(condition, message):
    if not condition:
        raise ValueError(message)


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def manifest_hash(directory):
    manifest = directory / "sdk-manifest.json"
    require(manifest.is_file() and manifest.resolve() == manifest, "Manifeste absent ou redirigé")
    return sha(manifest)


def repo_main():
    def git(*args):
        return subprocess.check_output(["git", "-C", KIT, *args], text=True, timeout=30).strip()
    head = git("rev-parse", "HEAD")
    require(git("branch", "--show-current") == "main" and not git("status", "--porcelain"),
            "Checkout Kit main propre requis")
    require(git("rev-parse", "refs/remotes/origin/main") == head, "Main distante en cache différente")
    require(git("ls-remote", "--heads", "origin", "refs/heads/main") == head + "\trefs/heads/main",
            "Main distante réelle différente")
    return head


def inspect(stable, incoming_hash, old_hash, main, *, rollback=False):
    require(stable.is_absolute() and stable.name == "ps4-kit" and stable.resolve() == stable,
            "Chemin stable absolu ps4-kit sans redirection requis")
    candidate = stable.with_name("ps4-kit-candidate")
    require(stable.parent.is_dir() and candidate.resolve() == candidate and candidate.is_dir(),
            "Candidat unique ps4-kit-candidate absent ou redirigé")
    require(candidate.stat().st_dev == stable.parent.stat().st_dev, "Volume candidat distinct")
    require(re.fullmatch(r"[a-f0-9]{64}", incoming_hash), "SHA candidat invalide")
    require(old_hash == "absent" or re.fullmatch(r"[a-f0-9]{64}", old_hash),
            "SHA courant invalide")
    require(not rollback or old_hash != "absent", "Retour arrière exige deux exports")
    expected = None if rollback else main
    incoming = VERIFY(candidate, expect_manifest_sha256=incoming_hash, expect_kit_commit=expected)
    commit = incoming.get("kit_commit", "")
    require(re.fullmatch(r"[a-f0-9]{40}", commit), "Commit candidat invalide")
    if rollback:
        require(subprocess.run(["git", "-C", KIT, "merge-base", "--is-ancestor", commit, main],
                               check=False).returncode == 0, "Candidat non ancêtre de main")
    if old_hash == "absent":
        require(not stable.exists() and not stable.is_symlink(), "Export stable déjà présent")
        previous = None
    else:
        require(stable.is_dir() and stable.stat().st_dev == candidate.stat().st_dev,
                "Export stable absent ou autre volume")
        require(old_hash != incoming_hash, "Manifestes identiques : aucune promotion nécessaire")
        current = VERIFY(stable, expect_manifest_sha256=old_hash)
        previous = current.get("kit_commit", "")
        require(re.fullmatch(r"[a-f0-9]{40}", previous), "Commit stable invalide")
    return dict(stable=str(stable), candidate=str(candidate), incoming_commit=commit,
                previous_commit=previous, incoming_sha256=incoming_hash, previous_sha256=old_hash,
                operation="rollback" if rollback else "promotion")


def exchange(stable, candidate, had_previous):
    """Un seul appel atomique. Aucun remplacement destructif en cas d'indisponibilité."""
    libc = ctypes.CDLL(None, use_errno=True)
    rename = getattr(libc, "renameat2", None)
    require(rename is not None, "renameat2 indisponible : aucune mutation")
    rename.argtypes = [ctypes.c_int, ctypes.c_char_p, ctypes.c_int, ctypes.c_char_p, ctypes.c_uint]
    rename.restype = ctypes.c_int
    # RENAME_EXCHANGE (2) ou RENAME_NOREPLACE (1), jamais de repli vers une copie.
    if rename(-100, os.fsencode(candidate), -100, os.fsencode(stable), 2 if had_previous else 1):
        err = ctypes.get_errno()
        raise OSError(err, os.strerror(err))
    fd = os.open(stable.parent, os.O_RDONLY | os.O_DIRECTORY)
    try:
        os.fsync(fd)
    finally:
        os.close(fd)


def apply(plan):
    stable, candidate = Path(plan["stable"]), Path(plan["candidate"])
    had_previous = plan["previous_sha256"] != "absent"
    require(manifest_hash(candidate) == plan["incoming_sha256"], "Candidat modifié après contrôle")
    if had_previous:
        require(manifest_hash(stable) == plan["previous_sha256"], "Stable modifié après contrôle")
    else:
        require(not stable.exists() and not stable.is_symlink(), "Stable apparu après contrôle")
    incoming = VERIFY(candidate, expect_manifest_sha256=plan["incoming_sha256"],
                      expect_kit_commit=plan["incoming_commit"])
    dates = {}
    if had_previous:
        previous = VERIFY(stable, expect_manifest_sha256=plan["previous_sha256"])
        dates = TIMES["synchronize"](stable, candidate, previous["files"], incoming["files"])
    exchange(stable, candidate, had_previous)
    require(manifest_hash(stable) == plan["incoming_sha256"],
            "Identité stable inattendue après échange atomique ; conserver les deux chemins")
    if had_previous:
        require(manifest_hash(candidate) == plan["previous_sha256"],
                "Identité rollback inattendue ; conserver les deux chemins")
    else:
        require(not candidate.exists() and not candidate.is_symlink(), "Candidat résiduel inattendu")
    status = "ROLLED_BACK_NOT_CONSUMER_VALIDATED" if plan["operation"] == "rollback" else "PROMOTED_NOT_CONSUMER_VALIDATED"
    return dict(plan, status=status,
                rollback_path=str(candidate) if had_previous else None, **dates)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--stable", type=Path, default=Path.home() / "dev/toolchains/ps4-kit")
    parser.add_argument("--candidate-manifest", required=True, metavar="SHA256")
    parser.add_argument("--current-manifest", required=True, metavar="SHA256|absent")
    parser.add_argument("--apply", action="store_true", help="Exécuter l'échange sous garde de volume")
    parser.add_argument("--rollback", action="store_true", help="Échanger les deux exports attestés")
    args = parser.parse_args()
    try:
        if args.apply:
            require(os.environ.get("PS4_KIT_DISK_GUARD") in (None, "required"), "Mode d'admission invalide")
            os.environ["PS4_KIT_DISK_GUARD"] = "required"
            admit = runpy.run_path(str(KIT / "scripts/disk_guard.py"))["admit_build"]
            admit(args.stable, 1, (args.stable.with_name("ps4-kit-candidate"),))
        plan = inspect(args.stable, args.candidate_manifest, args.current_manifest, repo_main(),
                       rollback=args.rollback)
        result = apply(plan) if args.apply else dict(plan, status="PLAN_READ_ONLY")
        if args.apply:
            # Keep lightweight construction identities, not extra SDK copies.
            snapshot = runpy.run_path(str(KIT / "toolchain/verify-sdk-static-transition.py"))["snapshot_verified_manifest"]
            cache=Path.home()/".cache/ps4-kit/sdk-manifests"
            for path in (Path(result["stable"]), Path(result["candidate"])):
                if path.is_dir():
                    try:
                        snapshot(path, VERIFY, cache)
                    except (OSError, ValueError, KeyError) as error:
                        print(f"Manifeste historique non sauvegardé : {error}", file=sys.stderr)
        print(json.dumps(result, indent=2))
    except (OSError, ValueError, KeyError, TypeError, subprocess.SubprocessError) as error:
        parser.exit(1, f"Promotion SDK refusée : {error}\n")


if __name__ == "__main__":
    main()
