#!/usr/bin/env python3
"""Produire un composant GPL d'en-têtes distinct du SDK MIT."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil

ROOT = Path(__file__).resolve().parent

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

PC = ("prefix=${pcfiledir}/../..\n"
      "Name: ps4-kit-avc-gpl\nDescription: Optional GPL AVC helpers\n"
      "Version: 1.0.0\nCflags: -I${prefix}/include\nLibs:\n")

def expected_files():
    """Canonical source closure of the published legacy common package."""
    source = json.loads((ROOT / "source.json").read_text())
    headers = ROOT / "include/ps4-kit-avc-gpl"
    if set(source["headers"]) != {f.name for f in headers.iterdir()}:
        raise ValueError("Inventaire source différent")
    result = {}
    for name, sha in source["headers"].items():
        if Path(name).name != name or digest(headers / name) != sha:
            raise ValueError("En-tête modifié : " + name)
        result["include/ps4-kit-avc-gpl/" + name] = sha
    if digest(ROOT / "LICENSE") != source["license_sha256"]:
        raise ValueError("Licence modifiée")
    result.update({
        "share/licenses/avc-gpl/LICENSE": source["license_sha256"],
        "share/licenses/avc-gpl/README.md": digest(ROOT/"README.md"),
        "share/avc-gpl-source.json": digest(ROOT/"source.json"),
        "lib/pkgconfig/ps4-kit-avc-gpl.pc": hashlib.sha256(PC.encode()).hexdigest(),
    })
    return result

def package(out):
    headers = ROOT / "include/ps4-kit-avc-gpl"
    expected = expected_files()
    if out.exists() or out.resolve() != out:
        raise ValueError("Préfixe neuf absolu requis")
    (out / "include").mkdir(parents=True)
    shutil.copytree(headers, out / "include/ps4-kit-avc-gpl")
    notice = out / "share/licenses/avc-gpl"
    notice.mkdir(parents=True)
    shutil.copyfile(ROOT / "LICENSE", notice / "LICENSE")
    shutil.copyfile(ROOT / "README.md", notice / "README.md")
    shutil.copyfile(ROOT / "source.json", out / "share/avc-gpl-source.json")
    pc = out / "lib/pkgconfig"
    pc.mkdir(parents=True)
    (pc / "ps4-kit-avc-gpl.pc").write_text(PC)
    files = sorted(x for x in out.rglob("*") if x.is_file())
    if {x.relative_to(out).as_posix(): digest(x) for x in files} != expected:
        raise ValueError("Paquet AVC différent des sources exactes")
    (out / "share/avc-gpl-artifacts.sha256").write_text("".join(
        f"{digest(x)}  {x.relative_to(out).as_posix()}\n" for x in files))
    return len(files)

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prefix", type=Path)
    args = parser.parse_args()
    print("AVC GPL :", package(args.prefix), "fichiers")
