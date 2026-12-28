#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Exporter des produits vérifiés de la recette Xiph, sans recette concurrente."""
import argparse
import json
from pathlib import Path
import runpy
import shutil
import tempfile

HERE = Path(__file__).resolve().parent
PORT = runpy.run_path(str(HERE / "install-xiph.py"))
PARENTS, LIBS = PORT["PARENTS"], PORT["LIBS"]
digest, inventory = PORT["digest"], PORT["inventory"]
PACKAGES = {"ogg": "Ogg", "vorbis": "Vorbis", "opus": "Opus",
            "opusfile": "OpusFile", "flac": "FLAC"}
PC = {
    "ogg": (("ogg", "ogg", (), ()),),
    "vorbis": (("vorbis", "vorbis", ("ogg",), ("m",)),
               ("vorbis", "vorbisenc", ("vorbis",), ()),
               ("vorbis", "vorbisfile", ("vorbis",), ())),
    "opus": (("opus", "opus", (), ("m",)),),
    "opusfile": (("opusfile", "opusfile", ("opus", "ogg"), ("m",)),),
    "flac": (("flac", "FLAC", ("ogg",), ("m", "pthread")),
             ("flac", "FLAC++", ("FLAC",), ("cxx-runtime",))),
}


def pc_id(lib):
    return lib.lower() if lib.startswith("FLAC") else lib


def version(pin):
    return Path(pin["url"]).name.split(".tar.")[0].rsplit("-", 1)[1]


def runtime(mode):
    return ["stdc++", "m"] if mode == "host" else ["c++", "c++abi", "m"]


def system_libs(libs, mode):
    return [v for lib in libs for v in (runtime(mode) if lib == "cxx-runtime" else [lib])]


def target(lib):
    for name, archives in LIBS.items():
        if lib in archives:
            return f"{PACKAGES[name]}::{lib}"
    raise ValueError(f"Bibliothèque inconnue : {lib}")


def metadata(name, root, deps, pins, mode, sdk_manifest):
    share = root / "share"
    share.mkdir()
    notice = "COPYING.Xiph" if name == "flac" else "COPYING"
    licenses = share / "licenses" / name
    licenses.mkdir(parents=True)
    (root / notice).rename(licenses / notice)
    (share / f"{name}-profile").write_text(mode + "\n")
    identity = {"profile": mode, "sdk_manifest_sha256": sdk_manifest,
                "source": pins[name], "version": version(pins[name]),
                "dependencies": deps,
                "recipe_sha256": digest(HERE / "install-xiph.py")}
    (share / f"{name}-identity.json").write_text(json.dumps(identity, indent=2) + "\n")
    pcdir = root / "lib/pkgconfig"
    pcdir.mkdir()
    for _comp, lib, required, system in PC[name]:
        req = []
        for dependency in required:
            comp = next(key for key, libs in LIBS.items() if dependency in libs)
            req.append(f"{pc_id(dependency)} = {version(pins[comp])}")
        include = " -I${includedir}/opus" if name in ("opus", "opusfile") else ""
        (pcdir / f"{pc_id(lib)}.pc").write_text(
            "prefix=${pcfiledir}/../..\nexec_prefix=${prefix}\nlibdir=${prefix}/lib\nincludedir=${prefix}/include\n\n"
            f"Name: {lib}\nDescription: Xiph static {lib}\nVersion: {version(pins[name])}\n"
            f"Libs: -L${{libdir}} -l{lib}\nRequires.private: {', '.join(req)}\n"
            f"Libs.private: {' '.join('-l' + x for x in system_libs(system, mode))}\n"
            f"Cflags: -I${{includedir}}{include}\n")
    pkg = PACKAGES[name]
    cmakedir = root / "lib/cmake" / pkg
    cmakedir.mkdir(parents=True)
    config = (HERE / "xiph-config.cmake.in").read_text().replace("@NAME@", name).replace("@PACKAGE@", pkg)
    for dependency, sha in deps.items():
        cfg = PACKAGES[dependency]
        config += (f'_xiph_require_{name}("{dependency}" "{cfg}" "{sha}" "${{XIPH_{dependency.upper()}_ROOT}}")\n')
    for _comp, lib, required, system in PC[name]:
        inc = ";${_xiph_prefix}/include/opus" if name in ("opus", "opusfile") else ""
        links = ";".join([target(d) for d in required] + system_libs(system, mode))
        config += f'_xiph_import_{name}("{target(lib)}" "{lib}" "${{_xiph_prefix}}/include{inc}" "{links}")\n'
    config += f"set({pkg}_FOUND TRUE)\n"
    config = config.replace("\$", "$")
    (cmakedir / f"{pkg}Config.cmake").write_text(config)
    (cmakedir / f"{pkg}ConfigVersion.cmake").write_text(
        f'set(PACKAGE_VERSION "{version(pins[name])}")\n'
        'if(PACKAGE_FIND_VERSION STREQUAL PACKAGE_VERSION)\n  set(PACKAGE_VERSION_EXACT TRUE)\n'
        '  set(PACKAGE_VERSION_COMPATIBLE TRUE)\nelse()\n  set(PACKAGE_VERSION_UNSUITABLE TRUE)\nendif()\n')
    manifest = share / f"{name}-artifacts.sha256"
    files = inventory(root)
    manifest.write_text("".join(f"{sha}  ./{path}\n" for path, sha in files.items()))
    return digest(manifest)


def main(args):
    out = args.output.absolute()
    sdk, cache = args.sdk.resolve(strict=True), args.cache.absolute()
    if out.exists() or out.resolve() != out:
        raise ValueError("Nouvelle destination absolue requise")
    if any(out.is_relative_to(p) or p.is_relative_to(out) for p in (sdk, cache)):
        raise ValueError("Destination distincte du SDK et cache requise")
    ports = PORT["prepare"](argparse.Namespace(sdk=sdk, archives=args.archives, output=cache,
                                                mode=args.mode, jobs=args.jobs))
    pins = json.loads((HERE / "xiph.lock.json").read_text())
    out.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out.parent) as temp:
        stage = Path(temp) / "export"
        stage.mkdir()
        manifests = {}
        for name, path in ports.items():
            root = stage / name
            shutil.copytree(path, root)
            deps = {d: manifests[d] for d in PARENTS.get(name, ())}
            manifests[name] = metadata(name, root, deps, pins, args.mode,
                                       digest(sdk / "sdk-manifest.json"))
        stage.rename(out)
    for name, sha in manifests.items():
        print(f"{name} {sha} {out / name}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("sdk", "archives", "cache", "output"):
        parser.add_argument("--" + key, type=Path, required=True)
    parser.add_argument("--mode", required=True, choices=("host", "debug", "release"))
    parser.add_argument("--jobs", type=int, default=2)
    try:
        main(parser.parse_args())
    except (OSError, ValueError) as err:
        parser.error(str(err))
