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
                          "ModPlugConfig.cmake"),
           "ffmpeg-rich": ("ffmpeg-rich-target.lock.json",
                           "build-ffmpeg.sh", "package-ffmpeg.sh", "finalize-ffmpeg.sh",
                           "test-ffmpeg.sh", "test-ffmpeg.c", "resolve-ffmpeg-rich.py",
                           "ffmpeg-rich-active-provider.py", "ffmpeg-9.1-fd-check.patch",
                           "check-zlib-provider.sh", "relocate-ffmpeg-pc.py", "FFmpegConfig.cmake",
                           "fontconfig-closure.sh", "libass-closure.sh", "test-dav1d-fixtures.h",
                           "check-oelf-dynamic.py"),
           "libcurl-8-22": ("build-libcurl.sh", "test-libcurl.sh", "test-libcurl.c",
                             "test-libcurl-http.c", "test-libcurl-h2.c", "relocate-curl-config.py",
                             "check-zlib-provider.sh", "check-oelf-dynamic.py", "CURLConfig.cmake")}


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def checked_file(path):
    if path.resolve() != path or not path.is_file() or path.is_symlink():
        raise ValueError(f"Fichier absent ou redirigé : {path}")
    return digest(path)


def key(provider, sdk, archive, existing=None):
    files = ["orbis-runtime.lock", "qualify-static-provider.py", "port-qualify.py",
             "port-cache.py", "verify-orbis-sdk.py", *RECIPES[provider]]
    # Source and build recipe remain pinned; the SDK itself is verified at
    # its actual identity, not at an unrelated historical provider commit.
    name = "ffmpeg-rich-target.lock.json" if provider in ("ffmpeg-rich", "libcurl-8-22") else f"{provider}.lock.json"
    lock = json.loads((ROOT / "toolchain" / name).read_text())
    identity = checked_file(sdk / "sdk-manifest.json")
    if provider == "ffmpeg-rich":
        source = json.loads((ROOT / "toolchain/ffmpeg-rich-active.lock.json").read_text())["source_archive_sha256"]
    elif provider == "libcurl-8-22":
        # Same exact source hash enforced independently by build-libcurl.sh.
        source = "f7ef3ae8a22e521f289803fe93543eb64c329b58aa73a9e224dfd915a2a5f4f7"
    else:
        source = lock["sha256"]
    if checked_file(archive) != source:
        raise ValueError("Archive source différente")
    result = {"sdk": identity, "source": source,
              "recipe": {f: checked_file(ROOT / "toolchain" / f) for f in files}}
    if provider == "ffmpeg-rich":
        result["recipe"]["runtime/ps4-kit/fd.h"] = checked_file(ROOT / "runtime/ps4-kit/fd.h")
        # Resolve the current standard, already-qualified dependency closure.
        # The retained receipt includes the actual dependency fingerprints,
        # not just the global Git commit or file timestamps.
        api = runpy.run_path(str(ROOT / "toolchain/ffmpeg-rich-active-provider.py"))
        resolver = runpy.run_path(str(ROOT / "toolchain/resolve-ffmpeg-rich.py"))
        result["roots"] = {}
        result["dependencies"] = {}
        current_roots = {mode:api["roots_for"](sdk,mode) for mode in ("debug","release")}
        contract = resolver["construction_contract"](sdk, lock, current_roots)
        for mode in ("debug", "release"):
            roots, _ = resolver["resolve_roots"](mode, sdk, current_roots[mode], contract)
            result["roots"][mode] = {n: str(p) for n, p in roots.items()}
            result["dependencies"][mode] = {
                n: identity if n == "zlib" else checked_file(p / "share" / (n + "-artifacts.sha256"))
                for n, p in roots.items()}
    if provider == "libcurl-8-22":
        # The 8.22 standard recipe verifies the SDK, version/profile and static
        # link closure; capture only canonical active provider inventories.
        inspector = runpy.run_path(str(ROOT / "scripts/promote-provider.py"))
        result["roots"] = {}
        result["dependencies"] = {}
        for mode in ("debug", "release"):
            roots = curl_roots(sdk, mode)
            result["roots"][mode] = roots
            result["dependencies"][mode] = {}
            for name, value in roots.items():
                prefix = Path(value)
                rel = "share/" + name + "-artifacts.sha256"
                if prefix.resolve() != prefix:
                    raise ValueError(f"Fournisseur cURL redirigé : {name}")
                fingerprint = checked_file(prefix / rel)
                files = inspector["verified_inventory"](prefix, {rel: fingerprint})
                marker = "share/" + name + "-profile"
                if marker not in files or (prefix / marker).read_text().strip() != mode:
                    raise ValueError(f"Profil cURL différent : {name}")
                result["dependencies"][mode][name] = fingerprint
        for f in sorted((ROOT / "toolchain").glob("curl-8.22.0-*.patch")):
            result["recipe"][f.name] = checked_file(f)
        for name in ("curl-8.22.0-security.json", "curl-8.22.0-security.series"):
            result["recipe"][name] = checked_file(ROOT / "toolchain" / name)
        for name in ("fd.h", "socket.h"):
            result["recipe"]["runtime/ps4-kit/"+name] = checked_file(ROOT / "runtime/ps4-kit" / name)
    return result


def curl_roots(sdk, mode):
    return {name: str(sdk.parent / ("ps4-kit-" + name) / "active" / mode)
            for name in ("openssl", "zstd", "brotli", "nghttp2", "tls")}


def fingerprint(provider, candidate):
    inspector = runpy.run_path(str(ROOT / "scripts/promote-provider.py"))
    label = {"ffmpeg-rich": "ffmpeg", "libcurl-8-22": "curl"}.get(provider, provider)
    specs = {f"{mode}/share/{label}-artifacts.sha256": checked_file(
        candidate / f"{mode}/share/{label}-artifacts.sha256") for mode in ("debug", "release")}
    inspector["verify"](candidate, specs)
    return specs


# Verification/dispatch changes do not alter the compilation recipe when
# the *actual* provider closure and source inputs still match. Recheck all
# loaded artifacts using the current validators before accepting reuse.
VALIDATION_ONLY = {"port-cache.py", "verify-orbis-sdk.py",
                   "ffmpeg-rich-active-provider.py", "resolve-ffmpeg-rich.py"}


# Reviewed metadata-only changes: package/test now read the exact generated
# closure rather than the repository's historical path. Compilation commands
# and installed payload stay unchanged. A future different hash is not exempt.
METADATA_EQUIVALENCES = {
    "package-ffmpeg.sh": (
        "25a17d17d5e6d515e85a062800d398eb03b06eb0c24a835ff3cfc2fda9d4cb15",
        "691f9ec60e0f2ebac74724c145ede5517892242cba8937df231e0736754c528c",
    ),
    "test-ffmpeg.sh": (
        "034784217e22e172240e50d3aea857d6f9034f7bffbb06af25d87918a7e5d31f",
        "adbae9261957291ea6fc45451e47938c53edb3d3f592b11d095ce8f18012c166",
    ),
    # #579 : seule l'entrée libmpq a été ajoutée à PROVIDERS. Les commandes,
    # les options et la construction des ports déjà présents sont identiques.
    # Une autre révision du répartiteur n'est pas exemptée.
    "port-qualify.py": (
        "bdd97a1c6fbe065af144649bff0e9c9d1c851b398c0a45618c813b43efa7ee8e",
        "21f6dc211fb761b0b7c705d2dcda27ad464ba4cc84f256f5cb8f68ecdab94778",
    ),
}


def compile_inputs(inputs):
    result = {k: v for k, v in inputs.items() if k != "sdk"}
    result["recipe"] = {k: METADATA_EQUIVALENCES[k][0] if k in METADATA_EQUIVALENCES
                        and v == METADATA_EQUIVALENCES[k][1] else v
                        for k, v in inputs["recipe"].items() if k not in VALIDATION_ONLY}
    if "dependencies" in inputs:
        result["dependencies"] = {}
        for mode, deps in inputs["dependencies"].items():
            result["dependencies"][mode] = {
                name: ("sdk-zlib" if name == "zlib" and value == inputs["sdk"] else value)
                for name, value in deps.items()}
    return result


def compatible_inputs(provider, before, after, prefix, sdk, archive):
    if compile_inputs(before) != compile_inputs(after):
        return False
    if before["sdk"] == after["sdk"]:
        return True
    # The historical receipt is bound to the exact inventoried artifacts by
    # refresh. Verify the old SDK manifest and actual provider source inputs.
    helper = runpy.run_path(str(ROOT / "toolchain/verify-sdk-static-transition.py"))
    verifier = runpy.run_path(str(ROOT / "toolchain/verify-orbis-sdk.py"))["verify"]
    reference = Path.home() / ".cache/ps4-kit/sdk-manifests" / (before["sdk"] + ".json")
    label = {"ffmpeg-rich": "ffmpeg", "libcurl-8-22": "curl"}.get(provider, provider)
    try:
        for mode in ("debug", "release"):
            package = prefix / mode
            manifest = "share/" + label + "-artifacts.sha256"
            sources = helper["provider_sources"](package, manifest, checked_file(package / manifest),
                                                  [archive.parent])
            helper["transition"](reference, sdk, sources, verifier, reference_sha=before["sdk"])
    except (OSError, ValueError, KeyError, TypeError) as error:
        print(f"Entrées de compilation modifiées ou non attestées : {error}", file=sys.stderr)
        return False
    print("Entrées de compilation conservées ; nouvelle liaison avec le SDK actif", file=sys.stderr)
    return True


def reuse_published_modplug(output, inputs, sdk, archive):
    """Reuse the original published ModPlug without inventing a cache receipt."""
    active = output.parent / "active"
    if output.exists() or (output.parent / ".port-cache.json").exists() or not active.is_dir():
        return False
    proof = json.loads((ROOT / "toolchain/libmodplug-active.lock.json").read_text())
    if (proof["source_lock_sha256"] != checked_file(ROOT / "toolchain/libmodplug.lock.json")
            or proof.get("reuse_recipe") != compile_inputs(inputs)["recipe"]):
        return False
    observed = fingerprint("libmodplug", active)
    expected = {mode + "/share/libmodplug-artifacts.sha256": proof["profiles"][mode]
                for mode in ("debug", "release")}
    if observed != expected:
        raise ValueError("Fournisseur ModPlug actif différent de la preuve publiée")
    origins = {(active / mode / "share/sdk-manifest.sha256").read_text().strip()
               for mode in ("debug", "release")}
    if len(origins) != 1:
        raise ValueError("Identités SDK ModPlug divergentes")
    before = dict(inputs, sdk=origins.pop())
    return compatible_inputs("libmodplug", before, inputs, active, sdk, archive)


def identity(path):
    st = path.stat()
    return [st.st_dev, st.st_ino]


def refresh(output, inputs, build, inventory, exchange, compatible=None):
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
        if previous.get("inputs") == inputs or (compatible and compatible(previous["inputs"], inputs, output)):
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
        if promoted.get("inputs") == inputs or (compatible and compatible(promoted["inputs"], inputs, active)):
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


def reuse_retained_active(output, inputs, transition, inventory, compatible):
    """An existing rollback protects mutation, not reuse of verified active files."""
    active = output.parent / "active"
    receipt = output.parent / ".port-cache.json"
    if not receipt.is_file() or receipt.is_symlink() or not active.is_dir() or active.is_symlink():
        raise ValueError("Rollback présent, reçu actif absent : conserver les préfixes")
    state = json.loads(receipt.read_text())
    actual = inventory(active)
    if (identity(active) != state.get("identity") or actual != state.get("artifacts")
            or actual != transition.get("active") or active.stat().st_ino != transition.get("active_inode")):
        raise ValueError("Fournisseur actif modifié : conserver les préfixes")
    if state["inputs"] == inputs or compatible(state["inputs"], inputs, active):
        return "REUSED_ACTIVE"
    raise ValueError("Entrées réellement modifiées ; retirer le rollback après contrôle des consommateurs")


def ffmpeg_commands(sdk, archive, mode, roots, work, spec, fself):
    base = [mode, "lgpl3", str(sdk)]
    dependencies = [roots[name] for name in ("openssl", "dav1d", "bzip2", "xz")]
    return (["bash", str(ROOT / "toolchain/build-ffmpeg.sh"), *base, str(archive),
             *dependencies, str(work), str(spec)],
            ["bash", str(ROOT / "toolchain/test-ffmpeg.sh"), *base, str(work / "prefix"),
             *dependencies, str(fself), "", str(spec)])


def curl_commands(sdk, archive, mode, roots, work, fself):
    dependencies = [roots[name] for name in ("openssl", "zstd", "brotli", "nghttp2", "tls")]
    return (["bash", str(ROOT / "toolchain/build-libcurl.sh"), mode, str(sdk), str(archive),
             *dependencies, str(work)],
            ["bash", str(ROOT / "toolchain/test-libcurl.sh"), mode, str(sdk), str(work / "prefix"),
             *dependencies, str(fself)])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("provider", choices=RECIPES)
    parser.add_argument("sdk", type=Path)
    parser.add_argument("archive", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--fself", type=Path)
    args = parser.parse_args()
    sdk, archive, output = (p.absolute() for p in (args.sdk, args.archive, args.output))
    if output.parent != sdk.parent / ("ps4-kit-" + args.provider):
        parser.error("Candidat dans la famille active du Kit requis")
    try:
        # The public entry point supplies the existing shared disk guard.
        guard = runpy.run_path(str(ROOT / "scripts/disk_guard.py"))
        if guard["TOKEN"] not in os.environ:
            raise ValueError("Admission du build requise : utiliser ps4-kit port --ensure")
        peak = {"ffmpeg-rich": 30, "libcurl-8-22": 5}.get(args.provider, 1) * guard["GB"]
        guard["admit"](output.parent, peak, 5 * guard["GB"], (output,))
        promotion = runpy.run_path(str(ROOT / "scripts/promote-provider.py"))
        transition = promotion["receipt"](output.parent)
        # A retained rollback is not the active provider; reuse may still be
        # proven without changing either directory.
        existing = output.parent / "active" if transition is not None else (
            output if output.is_dir() else output.parent / "active")
        if not existing.is_dir():
            existing = None
        def current_inputs():
            state = key(args.provider, sdk, archive, existing)
            if args.provider in ("ffmpeg-rich", "libcurl-8-22"):
                if args.fself is None or not args.fself.is_absolute() or not os.access(args.fself, os.X_OK):
                    raise ValueError("Outil de test cible explicite requis")
                state["fself"] = checked_file(args.fself)
            return state
        inputs = current_inputs()
        subprocess.run([sys.executable, "-B", str(ROOT / "toolchain/verify-orbis-sdk.py"),
                        "--output", str(sdk), "--expect-manifest-sha256", inputs["sdk"]], check=True)
        def compatible(before, after, prefix):
            return compatible_inputs(args.provider, before, after, prefix, sdk, archive)
        if args.provider == "libmodplug" and transition is None and reuse_published_modplug(output, inputs, sdk, archive):
            print("REUSED_ACTIVE")
            return
        if transition is not None:
            print(reuse_retained_active(output, inputs, transition,
                                        lambda p: fingerprint(args.provider, p), compatible))
            return
        def build(stage):
            if args.provider == "ffmpeg-rich":
                stage.mkdir()
                contract_path = stage.parent / "ffmpeg-construction.json"
                contract_path.write_text(json.dumps({"schema_version":1,"profile":"rich",
                    "sdk_manifest_sha256":inputs["sdk"],"providers":inputs["dependencies"]},indent=2)+"\n")
                env = dict(os.environ, PS4_KIT_FFMPEG_TARGET_LOCK=str(contract_path))
                for mode in ("debug", "release"):
                    work = stage.parent / mode
                    spec = stage.parent / f"{mode}-roots.json"
                    roots = inputs["roots"][mode]
                    spec.write_text(json.dumps(roots))
                    for cmd in ffmpeg_commands(sdk, archive, mode, roots, work, spec, args.fself):
                        subprocess.run(cmd, check=True, env=env)
                    (work / "prefix").rename(stage / mode)
            elif args.provider == "libcurl-8-22":
                stage.mkdir()
                env = dict(os.environ, PS4_KIT_CURL_VERSION="8.22.0")
                for mode in ("debug", "release"):
                    work = stage.parent / mode
                    for cmd in curl_commands(sdk, archive, mode, inputs["roots"][mode], work, args.fself):
                        subprocess.run(cmd, check=True, env=env)
                    (work / "prefix").rename(stage / mode)
            else:
                subprocess.run([sys.executable, "-B", str(ROOT / "toolchain" / f"qualify-{args.provider}.py"),
                                str(sdk), str(archive), str(stage)], check=True)
            if current_inputs() != inputs:
                raise ValueError("Entrées modifiées pendant le build")
        exchange = runpy.run_path(str(ROOT / "scripts/promote-sdk.py"))["exchange"]
        print(refresh(output, inputs, build, lambda p: fingerprint(args.provider, p), exchange,
                      compatible))
    except (OSError, ValueError, KeyError, TypeError, subprocess.SubprocessError) as error:
        parser.exit(1, f"Rafraîchissement du candidat refusé : {error}\n")


if __name__ == "__main__":
    main()
