#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Qualifier une application créée par le Kit avec fournisseurs commun et par mode."""
import argparse
import os
from pathlib import Path
import runpy
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
INFO = runpy.run_path(str(ROOT / "toolchain/sdk-info.py"))
NEW = runpy.run_path(str(ROOT / "toolchain/new-app.py"))


def package(provider, profile, config, version):
    selected = [p for p in provider["packages"] if p["profile"] == profile]
    if len(selected) != 1 or selected[0]["version"] != version:
        raise ValueError(f"Version ou profil inattendu : {provider['family']} {profile}")
    entry = selected[0]
    paths = [Path(p) for p in entry["cmake_config_files"] if Path(p).name == config]
    if len(paths) != 1 or (profile != "common" and entry["sdk_identity"] != "matches"):
        raise ValueError(f"Configuration ou identité SDK non qualifiée : {provider['family']}")
    return paths[0].parent


def qualify(sdk):
    sdk = sdk.absolute()
    identity = INFO["inspect"](sdk)["manifest_sha256"]
    toml = INFO["inspect_provider"](sdk, "tomlplusplus", identity)
    xxhash = INFO["inspect_provider"](sdk, "xxhash", identity)
    toml_path = package(toml, "common", "tomlplusplusConfig.cmake", "3.5.3")
    major = (sdk / "llvm-version.txt").read_text().strip().split(".")[0]
    env = dict(os.environ, PS4_KIT_SDK=str(sdk), LC_ALL="C")
    with tempfile.TemporaryDirectory(prefix="app-provider-test-", dir=ROOT/"build") as directory:
        app = NEW["create"]("MediaApp", Path(directory)/"app")
        with (app / "CMakeLists.txt").open("a") as out:
            out.write("""
find_package(tomlplusplus 3.5.3 EXACT CONFIG REQUIRED)
find_package(xxHash 0.8.4 EXACT CONFIG REQUIRED)
target_link_libraries(ps4_app PRIVATE tomlplusplus::tomlplusplus xxHash::xxhash)
""")
        (app / "main.cpp").write_text("""
#include <toml++/toml.hpp>
#include <xxhash.h>
#include <string>
extern "C" const char* greeting(void);
int main()
{
    auto values = toml::parse("title = 'Orbis'");
    const auto title = values["title"].value_or(std::string(greeting()));
    return XXH64(title.data(), title.size(), 0) == 0;
}
""")
        for mode in ("debug", "release"):
            xx_path = package(xxhash, mode, "xxHashConfig.cmake", "0.8.4")
            def run(args):
                return subprocess.check_output(args, cwd=app, env=env, text=True)
            run(["cmake", "--preset", mode, "-Dtomlplusplus_DIR="+str(toml_path),
                 "-DxxHash_DIR="+str(xx_path)])
            run(["cmake", "--build", "--preset", mode, "--parallel", "2"])
            output = run(["cmake", "--build", "--preset", mode])
            if "no work to do" not in output:
                raise ValueError("Le second build n'est pas incrémental")
            executable = app / "build" / mode / "MediaApp"
            symbols = run([f"llvm-nm-{major}", "--defined-only", str(executable)])
            if not any(line.endswith(" XXH64") for line in symbols.splitlines()):
                raise ValueError("xxHash absent de la liaison réelle")
            print(f"PASS {mode}: ELF {executable.stat().st_size} octets, xxHash lié, zéro action Ninja", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    try:
        qualify(parser.parse_args().sdk)
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        parser.exit(1, f"Qualification refusée : {error}\n")
