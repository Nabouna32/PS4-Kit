#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Synchroniser localement l'export SDK à partir des entrées déjà préparées."""
import argparse
import json
import os
from pathlib import Path
import runpy
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
PROMOTE = runpy.run_path(str(ROOT / "scripts/promote-sdk.py"))


def manifest(path):
    if not path.exists() and not path.is_symlink():
        return None
    if not path.is_dir() or path.resolve() != path:
        raise ValueError(f"Export absent ou redirigé : {path}")
    sha = PROMOTE["manifest_hash"](path)
    data = PROMOTE["VERIFY"](path, expect_manifest_sha256=sha)
    return {"commit": data["kit_commit"], "sha256": sha}


def plan(stable, main, inspect=manifest):
    candidate = stable.with_name("ps4-kit-candidate")
    if not stable.is_absolute() or stable.name != "ps4-kit" or stable.resolve() != stable:
        raise ValueError("Chemin stable absolu ps4-kit sans redirection requis")
    current = inspect(stable)
    if current and current["commit"] == main:
        return {"action": "CURRENT", "stable": current, "main": main}
    pending = inspect(candidate)
    action = "EXPORT" if pending is None else (
        "CHECK_AND_PROMOTE" if pending["commit"] == main else "ROLLBACK_PRESENT")
    return {"action": action, "stable": current, "candidate": pending, "main": main}


def execute(args, main, run):
    state = plan(args.stable, main)
    print(json.dumps(state, indent=2), flush=True)
    if state["action"] == "CURRENT":
        return
    if state["action"] == "ROLLBACK_PRESENT":
        raise ValueError("Export précédent conservé au chemin candidat ; retirer uniquement après vérification des consommateurs")
    candidate = args.stable.with_name("ps4-kit-candidate")
    if state["action"] == "EXPORT":
        runtime = args.runtime
        work = args.workspace or runtime / "mesa-work"
        c_inputs = args.c_inputs or runtime / "c-inputs"
        evidence = args.qualified or work / "native-proof"
        paths = (work, runtime, c_inputs, args.openorbis_archive, evidence, args.mesa_source)
        for path in paths:
            if not path.exists():
                raise ValueError(f"Entrée locale manquante : {path} (aucun téléchargement automatique)")
        run([str(ROOT / "ps4-kit"), "export", "--workspace", str(work),
             "--runtime", str(runtime), "--c-inputs", str(c_inputs),
             "--openorbis-archive", str(args.openorbis_archive), "--qualified", str(evidence),
             "--output", str(candidate), "--mesa-source", str(args.mesa_source)])
    incoming = manifest(candidate)
    if not incoming or incoming["commit"] != main:
        raise ValueError("Candidat différent du main attendu")
    run([str(ROOT / "ps4-kit"), "verify", "--output", str(candidate)])
    run([str(ROOT / "ps4-kit"), "check", str(candidate)])
    # Le script existant revérifie main, les manifestes, le volume et effectue
    # l'échange atomique. La preuve consommateur reste celle du prochain build.
    run([sys.executable, "-B", str(ROOT / "scripts/promote-sdk.py"),
         "--stable", str(args.stable), "--candidate-manifest", incoming["sha256"],
         "--current-manifest", state["stable"]["sha256"] if state["stable"] else "absent",
         "--apply"])
    final = manifest(args.stable)
    if final != incoming:
        raise ValueError("Identité stable inattendue après promotion")
    print(json.dumps({"action": "UPDATED", "stable": final}), flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    home = Path.home() / "dev"
    parser.add_argument("--stable", type=Path, default=home / "toolchains/ps4-kit")
    parser.add_argument("--runtime", type=Path, default=home / "build/ps4-kit-runtime-candidate")
    parser.add_argument("--workspace", type=Path)
    parser.add_argument("--c-inputs", type=Path)
    parser.add_argument("--qualified", type=Path)
    parser.add_argument("--openorbis-archive", type=Path,
                        default=home / "archives/openorbis-0.5.4-toolchain-llvm-18.tar.gz")
    parser.add_argument("--mesa-source", type=Path, default=home / "archives/mesa-reference.git")
    parser.add_argument("--apply", action="store_true", help="Construire, vérifier et promouvoir sous garde commune")
    args = parser.parse_args()
    try:
        main_commit = PROMOTE["repo_main"]()
        if not args.apply:
            print(json.dumps(plan(args.stable, main_commit), indent=2))
            return
        os.environ["PS4_KIT_DISK_GUARD"] = "required"
        # Chaque sous-commande hérite du même FD ; pas de fenêtre entre export,
        # contrôle et promotion. Pas de compilation d'application.
        guard = runpy.run_path(str(ROOT / "scripts/disk_guard.py"))
        guard["admit_build"](args.stable, 1)
        fd = int(os.environ[guard["TOKEN"]])
        def run(command):
            subprocess.run(command, cwd=ROOT, pass_fds=(fd,), check=True)
        execute(args, PROMOTE["repo_main"](), run)
    except (OSError, ValueError, KeyError, TypeError, subprocess.SubprocessError) as error:
        parser.exit(1, f"Synchronisation SDK : {error}\n")


if __name__ == "__main__":
    main()
