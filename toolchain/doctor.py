#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Diagnostiquer les prérequis locaux du Kit, sans construire ni installer."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import runpy
import shlex
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
VERSION = r"[0-9]+[.][0-9]+[.][0-9]+"
selected_sdk = runpy.run_path(str(ROOT / "toolchain/sdk-location.py"))["selected_sdk"]


def doctor_sdk(explicit, tools_only=False, environ=None, home=None):
    if tools_only:
        if explicit is not None:
            raise ValueError("--tools-only ne peut pas accompagner un chemin SDK")
        return None
    environ = os.environ if environ is None else environ
    root = selected_sdk(explicit, environ, home)
    # A new development machine may not have an export yet. An explicit
    # path or environment variable is never silently replaced or ignored.
    if explicit is None and "PS4_KIT_SDK" not in environ and not root.exists() and not root.is_symlink():
        return None
    return root



def required_llvm(sdk):
    if sdk is None:
        lock = (ROOT / "toolchain/orbis-runtime.lock").read_text()
        version = re.search(r"(?m)^LLVM_VERSION=(.+)$", lock)
        value = version.group(1).strip() if version else ""
        identity = None
    else:
        sdk = sdk.absolute()
        if not sdk.is_dir() or sdk.resolve() != sdk:
            raise ValueError("Racine SDK absente ou redirigée")
        manifest = sdk / "sdk-manifest.json"
        if not manifest.is_file() or manifest.is_symlink():
            raise ValueError("Manifeste absent ou redirigé")
        identity = hashlib.sha256(manifest.read_bytes()).hexdigest()
        verify = runpy.run_path(str(ROOT / "toolchain/verify-orbis-sdk.py"))["verify"]
        record = verify(sdk, expect_manifest_sha256=identity)
        version_file = sdk / "llvm-version.txt"
        if version_file.is_symlink() or version_file.resolve() != version_file:
            raise ValueError("Fichier version LLVM redirigé")
        raw = version_file.read_bytes()
        if hashlib.sha256(raw).hexdigest() != record["files"].get("llvm-version.txt", {}).get("sha256"):
            raise ValueError("Version LLVM non attestée")
        value = raw.decode("ascii").strip()
        if hashlib.sha256(manifest.read_bytes()).hexdigest() != identity:
            raise ValueError("Manifeste modifié pendant le diagnostic")
    if not re.fullmatch(VERSION, value):
        raise ValueError("Version LLVM absente ou invalide")
    return value, identity


def version_output(path):
    result = subprocess.run([path, "--version"], capture_output=True, text=True,
                            timeout=10, check=True)
    return result.stdout + "\n" + result.stderr


def llvm_requirements(llvm):
    major = llvm.split(".")[0]
    return [(f"{name}-{major}", pattern, llvm, None) for name, pattern in (
        ("clang", r"\bclang version "), ("clang++", r"\bclang version "),
        ("ld.lld", r"(?m)^LLD "), ("llvm-ar", r"\bLLVM version "),
        ("llvm-ranlib", r"\bLLVM version "), ("llvm-readelf", r"\bLLVM version "),
        ("llvm-nm", r"\bLLVM version "), ("llvm-objdump", r"\bLLVM version "))]


def diagnose(llvm, which=shutil.which, probe=version_output):
    required = llvm_requirements(llvm)
    required.extend([
        ("python3", r"\bPython ", None, (3, 11)),
        ("cmake", r"\bcmake version ", None, (3, 24)),
        ("ninja", r"(?m)^", None, (1, 0)),
        ("pkg-config", r"(?m)^", None, (0, 0)),
    ])
    report = []
    for name, pattern, exact, minimum in required:
        path = which(name)
        entry = {"tool": name, "path": path, "version": None, "status": "missing"}
        if path:
            try:
                output = probe(path)
                suffix = r"(?=\s|$)" if exact else r"(?![0-9.])"
                match = re.search(pattern + r"(" + VERSION + r"|[0-9]+[.][0-9]+)" + suffix, output)
                if match is None:
                    raise ValueError("Version non reconnue")
                value = match.group(1)
                entry["version"] = value
                compatible = (value == exact if exact else
                              tuple(map(int, value.split("."))) >= minimum)
                entry["status"] = "ok" if compatible else "wrong_version"
            except (OSError, ValueError, subprocess.SubprocessError) as error:
                entry["status"] = "unavailable"
                entry["error"] = str(error)
        report.append(entry)
    return report


def llvm_path_hint(sdk, llvm, tools, probe=version_output):
    """Proposer uniquement le répertoire frère canonique, sans changer le PATH."""
    if sdk is None:
        return None
    names = {name for name, _, _, _ in llvm_requirements(llvm)}
    if all(t["status"] == "ok" for t in tools if t["tool"] in names):
        return None
    folder = sdk.absolute().parent / f"llvm-{llvm}"
    candidate = folder / "bin"
    if not folder.exists() and not folder.is_symlink():
        return None
    result = {"directory": str(candidate), "status": "unavailable",
              "activation": None, "ready_after_activation": False}
    try:
        if not candidate.is_dir() or candidate.resolve() != candidate:
            raise ValueError("Répertoire LLVM voisin absent ou redirigé")
        for name in names:
            path = candidate / name
            if (not path.is_file() or not path.resolve(strict=True).is_relative_to(candidate)
                    or not os.access(path, os.X_OK)):
                raise ValueError(f"Outil LLVM voisin absent, redirigé ou non exécutable : {name}")
        verified = [entry for entry in diagnose(
            llvm, lambda name: str(candidate / name) if name in names else None, probe)
            if entry["tool"] in names]
        result["tools"] = verified
        if any(entry["status"] != "ok" for entry in verified):
            raise ValueError("Versions LLVM voisines non conformes")
    except (OSError, RuntimeError, ValueError) as error:
        result["error"] = str(error)
        return result
    result.update(status="verified", activation="export PATH=" + shlex.quote(str(candidate)) + ':"$PATH"',
                  ready_after_activation=all(t["status"] == "ok" for t in tools if t["tool"] not in names))
    return result


def disk_preflight(destination, peak_gb, *, guard=None, disk_usage=shutil.disk_usage,
                   temporary=None, access=os.access):
    """Mesurer le même budget que le garde, sans réserver ni créer un dossier."""
    if guard is None:
        guard = runpy.run_path(str(ROOT / "scripts/disk_guard.py"))
    gb=guard["GB"]
    peak, margin=(peak_gb*gb if type(peak_gb) is int else None), 5*gb
    target=destination.absolute()
    report={"destination":str(target), "peak_bytes":peak, "margin_bytes":margin,
            "measured_parent":None, "volume":None, "host_free_bytes":None,
            "destination_free_bytes":None, "warning":None,
            "guard_installed_detected":None, "reservation":False, "status":"unknown"}
    try:
        if type(peak_gb) is not int or peak_gb <= 0:
            raise ValueError("Budget pic strictement positif requis")
        path,key=guard["volume"](target)
        report.update(measured_parent=str(path),volume=key,
                      guard_installed_detected=guard["installed_guard"]())
        temp=Path(temporary if temporary is not None else (os.environ.get("TMPDIR") or "/tmp")).absolute()
        if not temp.is_dir() or not access(temp, os.W_OK | os.X_OK):
            raise ValueError("TMPDIR inaccessible")
        if guard["volume"](temp)[1]!=key:
            raise ValueError("TMPDIR et destination sur des volumes distincts")
        # Mesures instantanées uniquement : le vrai garde revérifie sous verrou.
        guest=disk_usage(path).free
        report["destination_free_bytes"]=guest
        host=guard["windows_free"]() if key=="windows-C" else guest
        report["host_free_bytes"]=host
        if type(host) is not int or host<0 or type(guest) is not int or guest<0:
            raise ValueError("Capacité inconnue")
        if host<200*gb:
            report["warning"]="Hôte sous 200 Go"
        report["status"]="refused"
        guard["check"](host,guest,peak,margin)
        report["status"]="capacity_ok"
    except (OSError,ValueError,TypeError,OverflowError,subprocess.SubprocessError) as error:
        report["error"]=str(error)
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", nargs="?", type=Path, help="Export à vérifier ; sinon PS4_KIT_SDK ou le chemin actif")
    parser.add_argument("--tools-only", action="store_true", help="Contrôler uniquement les outils, sans export")
    parser.add_argument("--json", action="store_true", help="Rapport structuré pour scripts")
    parser.add_argument("--build-dir",type=Path,help="Destination envisagée (non créée)")
    parser.add_argument("--peak-gb",type=int,help="Budget pic envisagé en Go décimaux, marge 5 Go ajoutée")
    args = parser.parse_args()
    if (args.build_dir is None)!=(args.peak_gb is None) or (args.peak_gb is not None and args.peak_gb<=0):
        parser.error("--build-dir et --peak-gb strictement positif sont requis ensemble")
    try:
        sdk=doctor_sdk(args.sdk,args.tools_only)
        version, identity = required_llvm(sdk)
        tools = diagnose(version)
    except (OSError, ValueError, TypeError, KeyError, AttributeError) as error:
        parser.exit(2, f"Diagnostic impossible : {error}\n")
    toolchain_ok = all(tool["status"] == "ok" for tool in tools)
    disk = disk_preflight(args.build_dir,args.peak_gb) if args.build_dir is not None else None
    ok = toolchain_ok and (disk is None or disk["status"]=="capacity_ok")
    hint = llvm_path_hint(sdk, version, tools)
    report = {"expected_llvm": version, "sdk_path": str(sdk) if sdk else None, "sdk_manifest_sha256": identity,
              "sdk_verified": identity is not None, "tools": tools, "ready": ok,
              "llvm_path_hint": hint, "toolchain_ready":toolchain_ok, "disk_preflight":disk}
    if args.json:
        print(json.dumps(report, indent=2, ensure_ascii=False))
    else:
        print(f"LLVM attendu : {version}")
        print(f"SDK : {sdk} ({identity})" if identity else "SDK : non fourni (non vérifié)")
        for tool in tools:
            state = "OK" if tool["status"] == "ok" else "ERREUR"
            print(f"{state} {tool['tool']} : {tool['version'] or tool['status']} "
                  f"{tool['path'] or ''} {tool.get('error', '')}".rstrip())
        if disk is not None:
            print("Capacité disque (mesure sans réservation) : " + disk["status"])
            print(f"Volume : {disk['volume'] or 'inconnu'} ; pic {disk['peak_bytes']} octets ; marge {disk['margin_bytes']} octets")
            for label,key in (("Hôte","host_free_bytes"),("Destination","destination_free_bytes")):
                print(f"{label} : "+(str(disk[key])+" octets libres" if disk[key] is not None else "inconnu"))
            if disk["warning"]:
                print("Attention : "+disk["warning"])
            if disk.get("error"):
                print("Erreur : "+disk["error"])
            print("Le garde revérifie les capacités sous verrou avant toute construction.")
        if not toolchain_ok:
            if hint and hint["status"] == "verified":
                print("LLVM voisin exact vérifié ; pour l'activer dans ce terminal :")
                print(hint["activation"])
                if not hint["ready_after_activation"]:
                    print("D'autres prérequis restent à corriger.")
                print("Relancer doctor après activation : aucun PATH modifié par cette commande.")
            elif hint:
                print("LLVM voisin non utilisable : " + hint["error"])
            print("Corriger les prérequis ou le PATH ; aucune installation automatique.")
        elif ok:
            print("Prérequis disponibles ; aucune compilation ni exécution PS4 réalisée.")
        else:
            print("Prérequis outils disponibles ; capacité disque non qualifiée.")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
