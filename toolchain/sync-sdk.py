#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Synchroniser localement l'export SDK à partir des entrées déjà préparées."""
import argparse
import json
import os
from pathlib import Path
import re
import runpy
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
PROMOTE = runpy.run_path(str(ROOT / "scripts/promote-sdk.py"))
LLVM_VERSION = dict(line.split("=", 1) for line in
                    (ROOT / "toolchain/orbis-runtime.lock").read_text().splitlines() if line)["LLVM_VERSION"]


def llvm_environment(environment, home, *, version=LLVM_VERSION):
    """Select the locked host compiler without changing the caller's PATH."""
    major = version.split(".", 1)[0]
    current_path = environment.get("PATH", "")
    local = home / "dev/toolchains" / f"llvm-{version}" / "bin"
    candidates = []
    if local.is_dir():
        path = current_path if current_path.split(os.pathsep)[0] == str(local) else (
            str(local) + (os.pathsep + current_path if current_path else ""))
        candidates.append((str(local), str(local), path))
    candidates.append(("PATH existant", current_path, current_path))

    failures = []
    for label, lookup_path, path in candidates:
        env = dict(environment, PATH=path)
        ok = True
        for name in (f"clang-{major}", f"clang++-{major}"):
            driver = shutil.which(name, path=lookup_path)
            if not driver:
                failures.append(f"{label} : {name} absent")
                ok = False
                break
            try:
                process = subprocess.run([driver, "--version"], env=env, text=True,
                                         capture_output=True, check=True, timeout=10)
            except (OSError, subprocess.SubprocessError) as error:
                failures.append(f"{label} : {name} inexécutable ({type(error).__name__})")
                ok = False
                break
            first_line = process.stdout.splitlines()[0] if process.stdout else ""
            match = re.search(r"\bclang version (\d+\.\d+\.\d+)\b", first_line)
            observed = match.group(1) if match else "inconnue"
            if observed != version:
                failures.append(f"{label} : {name} version {observed}")
                ok = False
                break
        if ok:
            if failures:
                print("LLVM : installation locale non retenue — " + "; ".join(failures),
                      file=sys.stderr, flush=True)
            print(f"LLVM {version} : {label}", flush=True)
            return env
    raise ValueError(f"LLVM {version} requis pour l'export ; " + "; ".join(failures)
                     + ". Installer la version verrouillée ou fournir son PATH (aucun téléchargement).")


def manifest(path):
    if not path.exists() and not path.is_symlink():
        return None
    if not path.is_dir() or path.resolve() != path:
        raise ValueError(f"Export absent ou redirigé : {path}")
    sha = PROMOTE["manifest_hash"](path)
    data = PROMOTE["VERIFY"](path, expect_manifest_sha256=sha)
    return {"commit": data["kit_commit"], "sha256": sha}


def same_export_payload(stable, candidate):
    if not stable.is_dir() or not candidate.is_dir():
        return False
    before = json.loads((candidate / "sdk-manifest.json").read_text())
    after = json.loads((stable / "sdk-manifest.json").read_text())
    return dict(before, kit_commit=after["kit_commit"]) == after


def retire_identical(stable, expected_current, expected_previous, *, inspect=manifest, snapshot=None):
    """Retrait explicite du seul rollback aux mêmes octets, sous garde du caller."""
    candidate = stable.with_name("ps4-kit-candidate")
    if (stable.name != "ps4-kit" or stable.resolve() != stable or candidate.resolve() != candidate
            or not candidate.is_dir() or candidate.is_symlink()):
        raise ValueError("Chemin de rollback invalide")
    if inspect(stable) != expected_current or inspect(candidate) != expected_previous:
        raise ValueError("Identités SDK modifiées ; rollback conservé")
    if not same_export_payload(stable, candidate):
        raise ValueError("Export physiquement différent ; rollback conservé")
    if snapshot is None:
        snapshot = runpy.run_path(str(ROOT / "toolchain/verify-sdk-static-transition.py"))["snapshot_verified_manifest"]
    cache = Path.home() / ".cache/ps4-kit/sdk-manifests"
    for path in (stable, candidate):
        snapshot(path, PROMOTE["VERIFY"], cache)
    # Reattestation after saving the lightweight history, before mutation.
    if inspect(stable) != expected_current or inspect(candidate) != expected_previous:
        raise ValueError("Export modifié pendant la sauvegarde ; rollback conservé")
    if not same_export_payload(stable, candidate):
        raise ValueError("Contenu modifié ; rollback conservé")
    shutil.rmtree(candidate)
    print("ROLLBACK_IDENTIQUE_RETIRÉ", expected_previous["sha256"], flush=True)


def archive_previous(stable, expected_current, expected_previous, *, inspect=manifest):
    """Preserve the exact previous stable export after our successful exchange."""
    candidate = stable.with_name("ps4-kit-candidate")
    if (not stable.is_absolute() or stable.name != "ps4-kit" or stable.resolve() != stable
            or candidate.resolve() != candidate or not stable.is_dir()
            or not candidate.is_dir() or candidate.is_symlink()):
        raise ValueError("Chemins d'archive SDK invalides")
    commit, sha = expected_previous["commit"], expected_previous["sha256"]
    if not re.fullmatch(r"[a-f0-9]{40}", commit) or not re.fullmatch(r"[a-f0-9]{64}", sha):
        raise ValueError("Identité du rollback invalide")
    archive = stable.with_name(f"ps4-kit-rollback-{commit[:12]}-{sha[:12]}")
    if archive.exists() or archive.is_symlink():
        raise ValueError(f"Archive SDK déjà présente : {archive} ; aucun remplacement")
    if (stable.stat().st_dev != candidate.stat().st_dev or
            candidate.stat().st_dev != archive.parent.stat().st_dev):
        raise ValueError("Archive SDK sur un volume distinct")
    if inspect(stable) != expected_current or inspect(candidate) != expected_previous:
        raise ValueError("Identités SDK modifiées ; rollback conservé")
    # Same atomic primitive as first promotion, RENAME_NOREPLACE. A path
    # appearing after the check must never be overwritten by rename.
    PROMOTE["exchange"](archive, candidate, False)
    if (inspect(stable) != expected_current or inspect(archive) != expected_previous
            or candidate.exists() or candidate.is_symlink()):
        raise ValueError("Identité d'archive inattendue ; conserver les chemins")
    print("ROLLBACK_ARCHIVÉ", str(archive), sha, flush=True)
    return archive


def plan(stable, main, inspect=manifest):
    candidate = stable.with_name("ps4-kit-candidate")
    if not stable.is_absolute() or stable.name != "ps4-kit" or stable.resolve() != stable:
        raise ValueError("Chemin stable absolu ps4-kit sans redirection requis")
    current = inspect(stable)
    if current and current["commit"] == main:
        return {"action": "CURRENT", "stable": current, "main": main}
    pending = inspect(candidate)
    action = "EXPORT" if pending is None else (
        "CHECK_AND_PROMOTE" if pending["commit"] == main else
        "ROLLBACK_IDENTICAL" if current and same_export_payload(stable, candidate) else "ROLLBACK_PRESENT")
    return {"action": action, "stable": current, "candidate": pending, "main": main}


def execute(args, main, run):
    state = plan(args.stable, main)
    print(json.dumps(state, indent=2), flush=True)
    candidate = args.stable.with_name("ps4-kit-candidate")
    prune = getattr(args, "retire_identical", False)
    if state["action"] == "CURRENT":
        if prune and candidate.is_dir() and same_export_payload(args.stable, candidate):
            retire_identical(args.stable, state["stable"], manifest(candidate))
        return
    if state["action"] == "ROLLBACK_PRESENT" or (state["action"] == "ROLLBACK_IDENTICAL" and not prune):
        raise ValueError("Export précédent conservé au chemin candidat ; retirer uniquement après vérification des consommateurs")
    if state["action"] in ("EXPORT", "ROLLBACK_IDENTICAL"):
        runtime = args.runtime
        work = args.workspace or runtime / "mesa-work"
        c_inputs = args.c_inputs or runtime / "c-inputs"
        evidence = args.qualified or work / "native-proof"
        paths = (work, runtime, c_inputs, args.openorbis_archive, evidence, args.mesa_source)
        for path in paths:
            if not path.exists():
                raise ValueError(f"Entrée locale manquante : {path} (aucun téléchargement automatique)")
        if state["action"] == "ROLLBACK_IDENTICAL":
            retire_identical(args.stable, state["stable"], state["candidate"])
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
    if state["stable"]:
        if prune and same_export_payload(args.stable, candidate):
            retire_identical(args.stable, final, state["stable"])
        else:
            # The previous identity is known: it was the stable export that
            # this transaction just exchanged. Do not apply this to an
            # arbitrary orphan present before an export.
            archive_previous(args.stable, final, state["stable"])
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
    parser.add_argument("--retire-identical", action="store_true",
                        help="Retirer le seul rollback aux octets identiques après contrôle des références externes")
    args = parser.parse_args()
    if args.retire_identical and not args.apply:
        parser.error("--retire-identical exige --apply et un contrôle préalable des références")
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
        tool_environment = None

        def run(command):
            nonlocal tool_environment
            # Resolve only when an actual export/check command is required.
            # CURRENT remains a no-op even on a shell without LLVM in PATH.
            if tool_environment is None:
                tool_environment = llvm_environment(os.environ, Path.home())
            subprocess.run(command, cwd=ROOT, env=tool_environment, pass_fds=(fd,), check=True)
        execute(args, PROMOTE["repo_main"](), run)
    except (OSError, ValueError, KeyError, TypeError, subprocess.SubprocessError) as error:
        parser.exit(1, f"Synchronisation SDK : {error}\n")


if __name__ == "__main__":
    main()
