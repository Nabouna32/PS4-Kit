#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Qualifier les futurs fichiers CMake sur les archives historiques intactes.

Le préfixe temporaire est uniquement un témoin de test, pas un paquet
distribuable. Les manifestes et archives originaux ne sont jamais modifiés.
"""
import argparse
import hashlib
from pathlib import Path
import shutil
import subprocess
import tempfile
import os

HERE = Path(__file__).resolve().parent
SPECS = {
    "crossguid": ("crossguid", "0.2.3", "crossguid::crossguid",
                  "test-crossguid.cpp", "crossguid-config.cmake", "libcrossguid.a"),
    "libraw": ("libraw", "0.22.3", "libraw::libraw",
               "test-libraw.c", "libraw-config.cmake", "libraw_r.a"),
    "cpython": ("PS4KitPython", "3.14.11", "PS4KitPython::Python",
                "test-cpython.c", "PS4KitPythonConfig.cmake", "libpython3.14.a"),
}


def sha(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def run(args, cwd=None, env=None, fail=False):
    result = subprocess.run([str(x) for x in args], cwd=cwd, env=env,
                            capture_output=True, text=True)
    if (result.returncode != 0) != fail:
        raise RuntimeError(result.stdout + result.stderr)
    return result.stdout + result.stderr


def qualify(args):
    sdk = args.sdk.resolve(strict=True)
    prefix = args.prefix.resolve(strict=True)
    proof = args.proof.resolve(strict=True)
    name, version, target, source, config, archive = SPECS[args.provider]
    original = prefix / "share" / (args.provider + "-artifacts.sha256")
    before = sha(original)
    run(["sha256sum", "--quiet", "-c", original], cwd=prefix)
    if (prefix / "share" / (args.provider + "-profile")).read_text().strip() != args.mode:
        raise ValueError("Profil de fournisseur différent")
    with tempfile.TemporaryDirectory(prefix="ps4kit-additive-package-") as work:
        root = Path(work)
        # Rejouer uniquement les nouvelles métadonnées CMake. Les archives,
        # includes et marqueurs restent ceux du paquet ancien, en lecture seule.
        fixture = root / "package"
        (fixture / "lib/cmake").mkdir(parents=True)
        for folder in ("include", "share"):
            (fixture / folder).symlink_to(prefix / folder, target_is_directory=True)
        for path in (prefix / "lib").iterdir():
            if path.name != "cmake":
                (fixture / "lib" / path.name).symlink_to(path, target_is_directory=path.is_dir())
        config_folder = fixture / "lib/cmake" / name
        shutil.copytree(prefix / "lib/cmake" / name, config_folder)
        for filename in (config, "ps4-kit-sdk-compatibility.cmake", "verify-sdk-additive.py"):
            shutil.copyfile(HERE / filename, config_folder / filename)
        source_dir = root / "consumer"
        source_dir.mkdir()
        shutil.copyfile(HERE / source, source_dir / source)
        (source_dir / "CMakeLists.txt").write_text(
            "cmake_minimum_required(VERSION 3.20)\nproject(probe C CXX)\n"
            f'find_package({name} {version} EXACT CONFIG REQUIRED PATHS "{fixture}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)\n'
            f'add_executable(probe {source})\n'
            "target_compile_options(probe PRIVATE -UNDEBUG)\n"
            f'target_link_libraries(probe PRIVATE {target})\n'
            "target_link_options(probe PRIVATE -Wl,-t)\n")
        env = dict(os.environ, PS4_KIT_MODE=args.mode)
        variables = [f"-D{key}={value}" for key, value in args.variable]
        common = ["cmake", "-G", "Ninja", "-S", source_dir,
                  f"-DCMAKE_TOOLCHAIN_FILE={sdk}/cmake/ps4-kit.cmake",
                  f"-DCMAKE_BUILD_TYPE={args.mode.capitalize()}",
                  f"-DPS4_KIT_EXPECTED_MANIFEST_SHA256={args.candidate_manifest}", *variables]
        # Le même paquet ancien doit d'abord refuser sans preuve.
        failure = run([*common, "-B", root / "reject"], env=env, fail=True)
        if "preuve additive verrouillée requise" not in failure:
            raise RuntimeError("Échec différent de la garde attendue : " + failure)
        result = run([*common, "-B", root / "build",
                      f"-DPS4_KIT_ADDITIVE_PROOF={proof}",
                      f"-DPS4_KIT_ADDITIVE_PROOF_SHA256={args.proof_sha256}"], env=env)
        if "compatibilité additive fournisseur vérifiée" not in result:
            raise RuntimeError("Admission additive non observée")
        trace = run(["cmake", "--build", root / "build"], env=env)
        if not any((fixture / "lib" / archive).as_posix() in line or
                   (prefix / "lib" / archive).as_posix() in line for line in trace.splitlines()):
            raise RuntimeError("Archive historique absente de la trace de liaison : " + archive)
        elf = root / "build/probe"
        oelf = root / "probe.oelf"
        run([args.create_fself, f"-in={elf}", f"-out={oelf}",
             "--eboot", root / "probe.eboot", "--paid", "0x3800000000000055"],
            env=dict(env, OO_PS4_TOOLCHAIN=str(sdk)))
        run(["cmake", f"-DOELF={oelf}", "-P", sdk / "cmake/check-oelf.cmake"], env=env)
        run(["python3", "-B", HERE / "check-oelf-dynamic.py", oelf], env=env)
        print(f"PASS {args.provider} {args.mode} : archive historique {sha(prefix/'lib'/archive)}, OELF {sha(oelf)}")
    if sha(original) != before:
        raise RuntimeError("Manifeste historique modifié")
    run(["sha256sum", "--quiet", "-c", original], cwd=prefix)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--provider", choices=SPECS, required=True)
    parser.add_argument("--mode", choices=("debug", "release"), required=True)
    parser.add_argument("--sdk", type=Path, required=True)
    parser.add_argument("--prefix", type=Path, required=True)
    parser.add_argument("--proof", type=Path, required=True)
    parser.add_argument("--proof-sha256", required=True)
    parser.add_argument("--candidate-manifest", required=True)
    parser.add_argument("--create-fself", type=Path, required=True)
    parser.add_argument("--variable", action="append", nargs=2, default=[])
    args = parser.parse_args()
    qualify(args)


if __name__ == "__main__":
    main()
