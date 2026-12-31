#!/usr/bin/env python3
"""Fabriquer un seul objet Zink corrigé à partir du Mesa exact déjà qualifié."""
import argparse
import hashlib
import json
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
ORIGINAL = """   unsigned build_id_len = build_id_length(note);
   assert(note && build_id_len <= BUILD_ID_EXPECTED_HASH_LENGTH);"""
REPLACEMENT = """   if (!note) {
      mesa_logw("zink: cache disabled: no build-id note");
      screen->disk_cache = NULL;
      return true;
   }
   unsigned build_id_len = build_id_length(note);
   if (!build_id_len || build_id_len > BUILD_ID_EXPECTED_HASH_LENGTH) {
      mesa_logw("zink: cache disabled: invalid build-id length");
      screen->disk_cache = NULL;
      return true;
   }"""


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def transform(text):
    if text.count(ORIGINAL) != 1:
        raise ValueError("Source Zink inattendue : vérification non appliquée")
    return text.replace(ORIGINAL, REPLACEMENT)


def build(sdk, mesa_root, prefix):
    for path in (sdk, mesa_root, prefix):
        if not path.is_absolute() or path.resolve() != path:
            raise ValueError("Chemin absolu canonique requis")
    if prefix.exists():
        raise ValueError("Préfixe neuf requis")
    sdk_manifest = json.loads((sdk / "sdk-manifest.json").read_text())
    proof = mesa_root / "native-proof/evidence.json"
    if digest(proof) != sdk_manifest["native_proof_sha256"]:
        raise ValueError("Mesa build différent du SDK")
    build_dir = mesa_root / "build-mesa-native"
    rows = json.loads((build_dir / "compile_commands.json").read_text())
    row, = [r for r in rows if r["file"].endswith("/zink_screen.c")]
    source = (build_dir / row["file"]).resolve(strict=True)
    source_sha = "795d0e6b736125ae3e92b620e7ebbb9ed47794665fe3a4997b625e76ac054e5d"
    if digest(source) != source_sha:
        raise ValueError("Source Zink différente : nouvelle qualification requise")
    args = shlex.split(row["command"])
    flags = args[:args.index("-MD")]
    llvm = sdk.parent / ("llvm-" + (sdk / "llvm-version.txt").read_text().strip()) / "bin"
    archive = sdk / "lib/libgallium-26.0.8.a"
    original = subprocess.check_output([llvm / "llvm-ar", "p", archive, "zink_screen.c.o"])
    with tempfile.TemporaryDirectory(prefix="kit-zink-") as directory:
        tmp = Path(directory)
        baseline = tmp / "baseline.o"
        subprocess.run([*flags, "-o", baseline, "-c", row["file"]], cwd=build_dir, check=True)
        if baseline.read_bytes() != original:
            raise ValueError("Objet Mesa de référence non reproductible")
        patched = tmp / source.name
        patched.write_text(transform(source.read_text()))
        obj = tmp / "zink_screen.o"
        subprocess.run([*flags, "-iquote", source.parent, "-o", obj, "-c", patched],
                       cwd=build_dir, check=True)
        # Exactement les mêmes symboles publics : le membre initial doit rester inutilisé.
        def symbols(path):
            rows = subprocess.check_output([llvm / "llvm-nm", "-g", "--defined-only", path], text=True)
            return sorted(x.split()[-1] for x in rows.splitlines() if x.strip())
        if symbols(baseline) != symbols(obj):
            raise ValueError("Interface du membre Zink modifiée")
        (prefix / "lib/pkgconfig").mkdir(parents=True)
        shutil.copyfile(obj, prefix / "lib/zink_screen.o")
    notice = prefix / "share/licenses/zink-cache-guard"
    notice.mkdir(parents=True)
    # Conserver la notice de la source Mesa, sans recopier l'archive Gallium.
    license_file = mesa_root / "mesa-stable/docs/license.rst"
    if not license_file.is_file():
        raise ValueError("Notice Mesa manquante")
    shutil.copyfile(license_file, notice / "mesa-license.rst")
    (prefix / "lib/pkgconfig/ps4-kit-zink-cache-guard.pc").write_text(
        "prefix=${pcfiledir}/../..\nName: ps4-kit-zink-cache-guard\n"
        "Description: Orbis Zink cache build-id guard\nVersion: 1.0.0\n"
        "Libs: ${prefix}/lib/zink_screen.o\n")
    (prefix / "share/zink-cache-guard-source.json").write_text(json.dumps({
        "url": "https://gitlab.freedesktop.org/mesa/mesa/-/tree/mesa-26.0.8",
        "version": "1.0.0", "mesa_source_sha256": source_sha,
        "mesa_archive_sha256": digest(archive),
        "original_object_sha256": hashlib.sha256(original).hexdigest(),
        "sdk_manifest_sha256": digest(sdk / "sdk-manifest.json")}, indent=2)+"\n")
    files = sorted(x for x in prefix.rglob("*") if x.is_file())
    (prefix / "share/zink-cache-guard-artifacts.sha256").write_text("".join(
        f"{digest(x)}  {x.relative_to(prefix).as_posix()}\n" for x in files))
    print("Zink : objet unique, interface publique exacte, archive de référence intacte")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("sdk", type=Path)
    p.add_argument("mesa_root", type=Path)
    p.add_argument("prefix", type=Path)
    a = p.parse_args()
    build(a.sdk, a.mesa_root, a.prefix)
