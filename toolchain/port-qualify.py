#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Qualifier un fournisseur facultatif avec les recettes et le garde existants."""
import argparse
import os
import runpy
import shutil
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
PROVIDERS = ("json-c", "libconfig", "libsamplerate", "libyaml", "xxhash", "highway", "libyuv", "qrcodegen", "utf8proc", "libcbor", "qoi", "meshoptimizer", "libevent", "libsodium", "libmodplug", "libmpq")


def command(provider, sdk, archive, output):
    if provider not in PROVIDERS:
        raise ValueError("Fournisseur inconnu")
    return [sys.executable, "-B", str(ROOT / "scripts/disk_guard.py"),
            "--kit-build", "--dest", str(output.parent),
            "--peak-bytes", "1000000000", "--", sys.executable, "-B",
            str(ROOT / "toolchain" / f"qualify-{provider}.py"),
            str(sdk), str(archive), str(output)]


def preflight(sdk, environ=None, doctor=None, which=shutil.which):
    """Sélectionner le LLVM exact sans modifier le shell ni masquer un conflit."""
    if doctor is None:
        doctor = runpy.run_path(str(ROOT / "toolchain/doctor.py"))
    env = dict(os.environ if environ is None else environ)
    version, _ = doctor["required_llvm"](sdk)
    recipe_version, _ = doctor["required_llvm"](None)
    if version != recipe_version:
        raise ValueError(f"LLVM du SDK {version} différent du verrou recette {recipe_version}")
    path = env.get("PATH", os.defpath)

    def report(search):
        return doctor["diagnose"](version, which=lambda name: which(name, path=search))

    tools = report(path)
    errors = [tool for tool in tools if tool["status"] != "ok"]
    if not errors:
        return env, f"Prérequis vérifiés : LLVM {version} dans le PATH"
    names = {name for name, *_ in doctor["llvm_requirements"](version)}
    detail = ", ".join(f"{tool['tool']}={tool['status']}" for tool in errors)
    # Un outil explicitement présent mais incorrect ne doit jamais être remplacé
    # silencieusement. Seul un manque de binaires LLVM autorise la sélection voisine.
    hint = doctor["llvm_path_hint"](sdk, version, tools)
    if (all(tool["tool"] in names and tool["status"] == "missing" for tool in errors)
            and hint and hint["status"] == "verified" and hint["ready_after_activation"]):
        selected = hint["directory"]
        new_path = selected + os.pathsep + path
        verified = report(new_path)
        original_paths = {tool["tool"]: tool.get("path") for tool in tools if tool["tool"] not in names}
        shadowed = [tool["tool"] for tool in verified if tool["tool"] in original_paths
                    and tool.get("path") != original_paths[tool["tool"]]]
        if all(tool["status"] == "ok" for tool in verified) and not shadowed:
            env["PATH"] = new_path
            return env, f"LLVM voisin exact sélectionné pour ce port : {selected}"
        detail = ", ".join([f"{tool['tool']}={tool['status']}"
                            for tool in verified if tool["status"] != "ok"]
                           + [f"{name}=outil hôte masqué" for name in shadowed])
    activation = (" ; activation explicite : " + hint["activation"]
                  if hint and hint.get("activation") else "")
    raise ValueError("Prérequis du port non conformes : " + detail + activation)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("component", choices=(*PROVIDERS, "ffmpeg-rich", "libcurl-8-22"))
    parser.add_argument("--sdk", required=True, type=Path)
    parser.add_argument("--archive", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path,
                        help="Nouveau candidat qualifié hors SDK (D/R et hôte selon le fournisseur), jamais promu automatiquement")
    parser.add_argument("--ensure", action="store_true",
                        help="Réutiliser ou reconstruire un candidat standard géré (libmodplug, ffmpeg-rich, libcurl-8-22)")
    parser.add_argument("--fself", type=Path, help="Outil de test cible explicite pour FFmpeg/cURL")
    parser.add_argument("--check-only", action="store_true",
                        help="Contrôler SDK, outils et archive sans construire ni écrire")
    args = parser.parse_args()
    validate = runpy.run_path(str(ROOT / "toolchain/qualify-static-provider.py"))["validate_paths"]
    try:
        if args.ensure:
            if args.component not in ("libmodplug", "ffmpeg-rich", "libcurl-8-22") or args.check_only:
                raise ValueError("Rafraîchissement standard indisponible pour ce port")
            sdk, archive, output = (p.absolute() for p in (args.sdk, args.archive, args.output))
            if (not sdk.is_dir() or sdk.resolve() != sdk or archive.resolve() != archive
                    or output.resolve() != output or output.name != "candidate"
                    or output.parent != sdk.parent / ("ps4-kit-" + args.component) or not output.parent.is_dir()):
                raise ValueError("Candidat standard canonique requis")
        else:
            if args.component in ("ffmpeg-rich", "libcurl-8-22"):
                raise ValueError("Utiliser --ensure pour ce port")
            sdk, archive, output = validate(args.sdk, args.archive, args.output)
        env, message = preflight(sdk)
        source = runpy.run_path(str(ROOT / "toolchain/port-source.py"))
        if args.component == "ffmpeg-rich":
            import json
            fingerprint = json.loads((ROOT / "toolchain/ffmpeg-rich-active.lock.json").read_text())["source_archive_sha256"]
        elif args.component == "libcurl-8-22":
            fingerprint = "f7ef3ae8a22e521f289803fe93543eb64c329b58aa73a9e224dfd915a2a5f4f7"
        else:
            _, fingerprint, _ = source["read_lock"](args.component)
        source["verify_existing"](archive, fingerprint)
    except (OSError, ValueError, TypeError, KeyError) as error:
        parser.error(str(error))
    print(message, flush=True)
    if args.check_only:
        print("SDK, outils et archive conformes ; aucun build ni admission disque.")
        return
    invocation = command("libmodplug" if args.component in ("ffmpeg-rich", "libcurl-8-22") else args.component, sdk, archive, output)
    if args.ensure:
        invocation[-4:] = [str(ROOT / "toolchain/port-cache.py"), args.component,
                           str(sdk), str(archive), str(output)]
        if args.component in ("ffmpeg-rich", "libcurl-8-22"):
            if args.fself is None:
                parser.error("--fself requis pour ce port")
            invocation[7] = "30000000000" if args.component == "ffmpeg-rich" else "5000000000"
            invocation.extend(("--fself", str(args.fself)))
    os.execve(invocation[0], invocation, env)


if __name__ == "__main__":
    main()
