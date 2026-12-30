#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Qualifier une application C/C++ sans CMake avec les fournisseurs actifs."""
import argparse
import json
import os
from pathlib import Path
import runpy
import shlex
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
INFO = runpy.run_path(str(ROOT / "toolchain/sdk-info.py"))


def qualify(sdk):
    sdk = sdk.absolute()
    identity = INFO["inspect"](sdk)["manifest_sha256"]
    major = (sdk / "llvm-version.txt").read_text().strip().split(".")[0]
    with tempfile.TemporaryDirectory(prefix="app-pkg-config-", dir=ROOT / "build") as directory:
        app = Path(directory)
        poison = app / "host-pc"
        poison.mkdir()
        (poison / "unwanted-host.pc").write_text(
            "Name: unwanted-host\nDescription: fixture locale\nVersion: 1.0\n")
        env = dict(os.environ, PKG_CONFIG_PATH=str(poison), PKG_CONFIG_LIBDIR=str(poison),
                   PKG_CONFIG_SYSROOT_DIR="/wrong-sysroot", LC_ALL="C")
        subprocess.run(["pkg-config", "--exists", "unwanted-host"], env=env, check=True)
        (app / "hash.c").write_text(
            "#include <xxhash.h>\nunsigned long long hash_data(void) { return XXH64(\"Orbis\", 5, 0); }\n")
        (app / "main.cpp").write_text("""
#include <libyuv.h>
extern "C" unsigned long long hash_data(void);
int main()
{
    uint8_t y[4]{16, 32, 64, 128}, u[1]{128}, v[1]{128}, ny[4]{}, uv[2]{};
    return libyuv::I420ToNV12(y, 2, u, 1, v, 1, ny, 2, uv, 2, 2, 2) != 0 ||
           hash_data() == 0;
}
""")
        for mode in ("debug", "release"):
            target = app / mode
            target.mkdir()
            env["PS4_KIT_MODE"] = mode
            def run(args):
                return subprocess.check_output(args, cwd=target, env=env, text=True)
            selection = json.loads(run([str(ROOT / "ps4-kit"), "info", str(sdk),
                                       "--provider", "xxhash", "--provider", "libyuv",
                                       "--pkg-config-args", mode, "--json"]))
            if (selection["sdk_manifest_sha256"] != identity or
                    {p["family"]:(p["version"], p["profile"]) for p in selection["packages"]} !=
                    {"xxhash":("0.8.4", mode), "libyuv":("2000", mode)}):
                raise ValueError("Versions ou profils pkg-config différents")
            command = selection["args"]
            if subprocess.run(command + ["--exists", "unwanted-host"], env=env).returncode == 0:
                raise ValueError("Métadonnée hôte accessible")
            modules = ["libxxhash", "libyuv"]
            cflags = shlex.split(run(command + ["--cflags", *modules]))
            libs = shlex.split(run(command + ["--libs", *modules]))
            if any("/wrong-sysroot" in x or str(poison) in x for x in cflags + libs):
                raise ValueError("Environnement hôte non isolé")
            run([str(sdk / "bin/ps4-kit-cc"), *cflags, "-c", str(app / "hash.c"), "-o", "hash.o"])
            run([str(sdk / "bin/ps4-kit-c++"), *cflags, "-c", str(app / "main.cpp"), "-o", "main.o"])
            run([str(sdk / "bin/ps4-kit-c++"), "main.o", "hash.o", *libs,
                 "-Wl,-Map,link.map", "-o", "MediaApp"])
            # Ici le résultat est l'ELF brut du lieur, pas l'OELF produit
            # par l'étape d'empaquetage. Vérifier ses tables sans fabriquer de PKG.
            run(["python3", "-B", str(ROOT / "toolchain/check-oelf-dynamic.py"), "MediaApp"])
            header = run([f"llvm-readelf-{major}", "-h", "MediaApp"])
            if "Advanced Micro Devices X86-64" not in header:
                raise ValueError("ELF cible inattendu")
            link_map = (target / "link.map").read_text()
            for family, archive in (("xxhash", "libxxhash.a"), ("libyuv", "libyuv.a")):
                prefix = sdk.parent / ("ps4-kit-" + family) / "active" / mode
                if str(prefix / "lib" / archive) not in link_map:
                    # LLD peut conserver lexiquement les deux remontées depuis pkgconfig.
                    alt = str(prefix / "lib/pkgconfig") + "/../../lib/" + archive
                    if alt not in link_map:
                        raise ValueError(f"Archive {family} non attestée dans la carte")
            symbols = run([f"llvm-nm-{major}", "--defined-only", "MediaApp"])
            for name in ("XXH64", "I420ToNV12"):
                if not any(line.endswith(" " + name) for line in symbols.splitlines()):
                    raise ValueError(f"Symbole {name} absent")
            print(f"PASS {mode}: ELF {(target / 'MediaApp').stat().st_size} octets, "
                  "archives actives exactes ; métadonnée hôte refusée", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    try:
        qualify(parser.parse_args().sdk)
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        parser.exit(1, f"Qualification refusée : {error}\n")
