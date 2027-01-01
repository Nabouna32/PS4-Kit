#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Admission d'un SDK par identité exacte ou extension additive explicitement attestée."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import runpy
import subprocess
import sys


def require(condition, message):
    if not condition:
        raise ValueError(message)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def read_regular(path):
    require(path.is_absolute() and path.resolve() == path and path.is_file()
            and not path.is_symlink(), "Fichier de qualification absent ou redirigé")
    return path.read_bytes()


def hex_id(value, size):
    return isinstance(value, str) and re.fullmatch(r"[a-f0-9]{%d}" % size, value)


def prove_delta(raw, proof, built_sha, candidate_sha):
    require(set(proof) == {"schema_version", "reference", "candidate", "added", "unchanged_files"}
            and proof["schema_version"] == 1, "Format de preuve additive inconnu")
    for identity in (proof["reference"], proof["candidate"]):
        require(set(identity) == {"commit", "manifest_sha256"} and
                hex_id(identity["commit"], 40) and hex_id(identity["manifest_sha256"], 64),
                "Identité de preuve invalide")
    require(proof["reference"]["manifest_sha256"] == built_sha and
            proof["candidate"]["manifest_sha256"] == candidate_sha and
            sha(raw) == candidate_sha and built_sha != candidate_sha,
            "Preuve non liée aux manifestes de construction et de consommation")
    manifest = json.loads(raw)
    require(manifest["schema_version"] == 2 and manifest["name"] == "PS4 Kit" and
            manifest["kit_commit"] == proof["candidate"]["commit"], "SDK candidat différent")
    added = proof["added"]
    require(isinstance(added, dict) and type(proof["unchanged_files"]) is int
            and proof["unchanged_files"] >= 0 and
            len(manifest["files"]) == proof["unchanged_files"] + len(added),
            "Inventaire additif divergent")
    for name, metadata in added.items():
        require(re.fullmatch(r"include/ps4-kit/[a-zA-Z0-9_-]+\.(h|hpp)", name) and
                set(metadata) == {"sha256", "executable"} and hex_id(metadata["sha256"], 64) and
                metadata["executable"] is False and manifest["files"].get(name) == metadata,
                "Ajout non admissible : " + name)
        del manifest["files"][name]
    manifest["kit_commit"] = proof["reference"]["commit"]
    original = (json.dumps(manifest, indent=2) + "\n").encode()
    require(sha(original) == built_sha,
            "Le contrat de construction n'est pas reconstitué à l'octet près")


def derive_delta(reference_raw, candidate_raw):
    """Construire le contrat standard sans inventer une compatibilité."""
    reference, candidate = json.loads(reference_raw), json.loads(candidate_raw)
    require(reference["schema_version"] == candidate["schema_version"] == 2 and
            reference["name"] == candidate["name"] == "PS4 Kit",
            "Contrats SDK v2 requis")
    before, after = reference["files"], candidate["files"]
    require(isinstance(before, dict) and isinstance(after, dict) and
            all(after.get(name) == metadata for name, metadata in before.items()),
            "Fichier existant modifié ou retiré")
    require(reference["kit_commit"] != candidate["kit_commit"],
            "Commit candidat identique : pas d'évolution additive")
    proof = {"schema_version": 1,
             "reference": {"commit": reference["kit_commit"],
                           "manifest_sha256": sha(reference_raw)},
             "candidate": {"commit": candidate["kit_commit"],
                           "manifest_sha256": sha(candidate_raw)},
             "added": {name: metadata for name, metadata in after.items() if name not in before},
             "unchanged_files": len(before)}
    prove_delta(candidate_raw, proof, proof["reference"]["manifest_sha256"],
                proof["candidate"]["manifest_sha256"])
    return proof


def provider_rules(record):
    require(isinstance(record, dict) and set(record) == {"schema_version", "rules"}
            and record["schema_version"] == 1 and isinstance(record["rules"], list),
            "Catalogue de compatibilité SDK invalide")
    seen = set()
    for rule in record["rules"]:
        require(isinstance(rule, dict) and
                set(rule) == {"schema_version", "reference", "added", "unchanged_files"}
                and rule["schema_version"] == 1, "Règle de fournisseur invalide")
        reference = rule["reference"]
        require(isinstance(reference, dict) and set(reference) == {"commit", "manifest_sha256"}
                and hex_id(reference["commit"], 40) and hex_id(reference["manifest_sha256"], 64)
                and isinstance(rule["added"], dict)
                and type(rule["unchanged_files"]) is int and rule["unchanged_files"] >= 0,
                "Identité de règle fournisseur invalide")
        expected = reference["manifest_sha256"]
        require(expected not in seen, "Compatibilité SDK fournisseur ambiguë")
        seen.add(expected)
    return record["rules"]


def provider_rule(recipe_path, expected):
    rules = provider_rules(json.loads(read_regular(recipe_path)))
    return next((rule for rule in rules if rule["reference"]["manifest_sha256"] == expected), None)


def extend_provider_rules(reference_raw, candidate_raw, previous_catalogue):
    """Prolonger toutes les origines attestées, sans modifier leurs identités."""
    direct = derive_delta(reference_raw, candidate_raw)
    rules = [{key: value for key, value in direct.items() if key != "candidate"}]
    for previous in provider_rules(previous_catalogue):
        origin = previous["reference"]
        require(origin["commit"] not in (direct["reference"]["commit"], direct["candidate"]["commit"]) and
                origin["manifest_sha256"] != direct["reference"]["manifest_sha256"],
                "Origine historique identique à la référence actuelle")
        # Vérifier la règle précédente contre le véritable manifeste actif,
        # et non contre un vieux catalogue ou un simple nombre d'en-têtes.
        prove_delta(reference_raw, dict(previous, candidate=direct["reference"]),
                    origin["manifest_sha256"], direct["reference"]["manifest_sha256"])
        require(not (previous["added"].keys() & direct["added"].keys()),
                "Ajouts historiques superposés")
        added = dict(sorted((previous["added"] | direct["added"]).items()))
        combined = dict(previous, added=added)
        prove_delta(candidate_raw, dict(combined, candidate=direct["candidate"]),
                    origin["manifest_sha256"], direct["candidate"]["manifest_sha256"])
        rules.append(combined)
    result = {"schema_version": 1, "rules": rules}
    provider_rules(result)
    return result


def matches_additive_rule(raw, expected, recipe):
    """Cheap applicability check, never an admission or physical proof."""
    reconstructed=json.loads(raw)
    inventory=reconstructed["files"]
    if (len(inventory)!=recipe["unchanged_files"]+len(recipe["added"]) or
            any(inventory.get(name)!=metadata for name,metadata in recipe["added"].items())):
        return False
    for name in recipe["added"]:
        del inventory[name]
    reconstructed["kit_commit"]=recipe["reference"]["commit"]
    return sha((json.dumps(reconstructed,indent=2)+"\n").encode())==expected


def verify_provider_addition(sdk, expected, verifier, recipe_path):
    """Admettre uniquement l'ajout public explicitement qualifié par le Kit.

    Le manifeste de départ et les octets ajoutés sont figés, pas le commit
    de documentation du prochain export. La preuve calculée est liée à
    l'identité exacte du candidat, puis son inventaire physique est vérifié.
    """
    raw = read_regular(sdk / "sdk-manifest.json")
    actual_sha = sha(raw)
    recipe = provider_rule(recipe_path, expected)
    require(recipe is not None and set(recipe) == {"schema_version", "reference", "added", "unchanged_files"}
            and recipe["schema_version"] == 1
            and recipe["reference"]["manifest_sha256"] == expected,
            "Compatibilité SDK fournisseur non attestée")
    actual = json.loads(raw)
    proof = dict(recipe, candidate={"commit": actual["kit_commit"],
                                    "manifest_sha256": actual_sha})
    require(proof["reference"]["commit"] != proof["candidate"]["commit"],
            "Commit SDK identique pour des fichiers différents")
    prove_delta(raw, proof, expected, actual_sha)
    result = verifier(sdk, expect_manifest_sha256=actual_sha)
    require(read_regular(sdk / "sdk-manifest.json") == raw,
            "SDK modifié pendant la qualification")
    return result


def verify_provider_sdk(sdk, expected, verifier, recipe_path, *, provider=None, package_manifest=None):
    """Use exact/additive identity, or verify static compilation inputs before relink."""
    manifest = sdk / "sdk-manifest.json"
    if not manifest.is_file() or manifest.is_symlink():
        return verifier(sdk, expect_manifest_sha256=expected)
    raw = read_regular(manifest)
    actual = sha(raw)
    if actual == expected:
        return verifier(sdk, expect_manifest_sha256=expected)
    recipe = provider_rule(recipe_path, expected) if recipe_path.is_file() else None
    if recipe is not None and matches_additive_rule(raw,expected,recipe):
        try:
            return verify_provider_addition(sdk, expected, verifier, recipe_path)
        except ValueError:
            pass  # A genuinely different SDK may still preserve the provider inputs.
    if provider is not None and package_manifest is not None:
        helper = runpy.run_path(str(Path(__file__).with_name("verify-sdk-static-transition.py")))
        manifests = [p for p in (provider/"share").glob("*-artifacts.sha256")
                     if sha(read_regular(p)) == package_manifest]
        if len(manifests) == 1:
            cache=Path.home()/".cache/ps4-kit/sdk-manifests"
            archives=[sdk.parent.parent/"archives", Path.home()/".cache/kodi-ps4/source-archives"]
            # Only a canonical digest can become a cache filename. Let the
            # verifier diagnose all other identities, as before.
            if not hex_id(expected,64):
                return verifier(sdk, expect_manifest_sha256=expected)
            exact=cache/(expected+".json")
            candidates=([exact] if exact.is_file() else []) + [
                p for p in sorted(cache.glob("*.json"))
                if p!=exact and hex_id(p.stem,64)]
            for previous in candidates:
                try:
                    old=read_regular(previous); identity=sha(old)
                    if previous.stem != identity or identity == actual:
                        continue
                    if identity != expected:
                        if recipe is None or not matches_additive_rule(old,expected,recipe):
                            continue
                        origin=json.loads(old)
                        prove_delta(old, dict(recipe, candidate={"commit":origin["kit_commit"],
                                                               "manifest_sha256":identity}), expected, identity)
                    sources=helper["provider_sources"](provider,str(manifests[0].relative_to(provider)),
                                                       package_manifest,archives)
                    result=helper["transition"](previous,sdk,sources,verifier,reference_sha=identity)
                    if result["state"] == "relink_required":
                        print(f"{provider.name}: bibliothèque conservée ; liaison avec le SDK actif",file=sys.stderr)
                        return verifier(sdk, expect_manifest_sha256=actual)
                except (OSError, KeyError, TypeError, ValueError, subprocess.SubprocessError) as error:
                    print(f"Transition statique non démontrée : {error}",file=sys.stderr)
    return verifier(sdk, expect_manifest_sha256=expected)


def verify_recorded_provider_sdk(sdk, mode, provider, files, package_manifest,
                                verifier, recipe_path, *, expected_origin=None):
    """Use the build identity in the already verified package inventory.

    A source lock identifies the source, not a future build's SDK. A native
    host package has no target SDK linkage; legacy host marker is only
    checked for integrity if it exists. Target markers remain mandatory.
    """
    require(mode in ("host", "debug", "release"), "Profil fournisseur invalide")
    marker = "share/sdk-manifest.sha256"
    origin = None
    if marker in files:
        raw = read_regular(provider / marker)
        require(sha(raw) == files[marker], "Marqueur SDK fournisseur modifié")
        text = raw.decode("ascii")
        require(re.fullmatch(r"[a-f0-9]{64}\n", text), "Origine SDK fournisseur invalide")
        origin = text.strip()
    if mode == "host":
        current = sha(read_regular(sdk / "sdk-manifest.json"))
        return verifier(sdk, expect_manifest_sha256=current)
    require(origin is not None, "Origine SDK cible absente")
    require(expected_origin is None or origin == expected_origin,
            "Origine SDK cible différente de l'attestation active")
    return verify_provider_sdk(sdk, origin, verifier, recipe_path,
                               provider=provider, package_manifest=package_manifest)


def admit(sdk, built_sha, candidate_sha, proof_path=None, proof_sha=None):
    require(hex_id(built_sha, 64) and hex_id(candidate_sha, 64), "Empreinte SDK invalide")
    raw = read_regular(sdk / "sdk-manifest.json")
    require(sha(raw) == candidate_sha, "SDK consommateur non verrouillé")
    manifest = json.loads(raw)
    require(manifest["schema_version"] == 2 and manifest["name"] == "PS4 Kit",
            "Contrat SDK inconnu")
    if built_sha == candidate_sha:
        require(proof_path is None and proof_sha is None, "Preuve additive superflue")
        result = "EXACT"
    else:
        require(proof_path is not None and hex_id(proof_sha, 64),
                "Preuve additive explicitement verrouillée requise")
        proof_raw = read_regular(proof_path)
        require(sha(proof_raw) == proof_sha, "Empreinte de preuve additive différente")
        prove_delta(raw, json.loads(proof_raw), built_sha, candidate_sha)
        result = "ADDITIVE"
    verifier = sdk / "bin/verify-orbis-sdk.py"
    require(sha(read_regular(verifier)) == manifest["files"]["bin/verify-orbis-sdk.py"]["sha256"],
            "Vérificateur du SDK différent")
    subprocess.run([sys.executable, "-B", str(verifier), "--output", str(sdk)],
                   check=True, stdout=sys.stderr)
    require(read_regular(sdk / "sdk-manifest.json") == raw, "SDK modifié pendant le contrôle")
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk", type=Path, required=True)
    parser.add_argument("--built-manifest", required=True)
    parser.add_argument("--candidate-manifest", required=True)
    parser.add_argument("--proof", type=Path)
    parser.add_argument("--proof-sha256")
    args = parser.parse_args()
    try:
        print(admit(args.sdk, args.built_manifest, args.candidate_manifest,
                    args.proof, args.proof_sha256))
    except (OSError, KeyError, TypeError, ValueError, subprocess.SubprocessError) as error:
        parser.exit(1, f"Admission SDK refusée : {error}\n")


if __name__ == "__main__":
    main()
