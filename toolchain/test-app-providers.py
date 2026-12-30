#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Qualifier une application créée par le Kit avec fournisseurs commun et par mode."""
import argparse
import json
import os
from pathlib import Path
import runpy
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
INFO = runpy.run_path(str(ROOT / "toolchain/sdk-info.py"))
NEW = runpy.run_path(str(ROOT / "toolchain/new-app.py"))


def qualify(sdk):
    sdk = sdk.absolute()
    identity = INFO["inspect"](sdk)["manifest_sha256"]
    major = (sdk / "llvm-version.txt").read_text().strip().split(".")[0]
    env = dict(os.environ, PS4_KIT_SDK=str(sdk), LC_ALL="C")
    with tempfile.TemporaryDirectory(prefix="app-provider-test-", dir=ROOT/"build") as directory:
        app = NEW["create"]("MediaApp", Path(directory)/"app")
        with (app / "CMakeLists.txt").open("a") as out:
            out.write("""
find_package(tomlplusplus 3.5.3 EXACT CONFIG REQUIRED)
find_package(xxHash 0.8.4 EXACT CONFIG REQUIRED)
find_package(libyuv 2000 EXACT CONFIG REQUIRED)
target_link_libraries(ps4_app PRIVATE tomlplusplus::tomlplusplus xxHash::xxhash libyuv::yuv)
""")
        (app / "main.cpp").write_text("""
#include <toml++/toml.hpp>
#include <xxhash.h>
#include <libyuv.h>
#include <string>
extern "C" const char* greeting(void);
int main()
{
    auto values = toml::parse("title = 'Orbis'");
    const auto title = values["title"].value_or(std::string(greeting()));
    uint8_t y[4]{16, 32, 64, 128}, u[1]{128}, v[1]{128}, ny[4]{}, uv[2]{};
    return libyuv::I420ToNV12(y, 2, u, 1, v, 1, ny, 2, uv, 2, 2, 2) != 0 ||
           XXH64(title.data(), title.size(), 0) == 0;
}
""")
        for mode in ("debug", "release"):
            def run(args):
                return subprocess.check_output(args, cwd=app, env=env, text=True)
            selection = json.loads(run([str(ROOT/"ps4-kit"), "info", str(sdk),
                                       "--provider", "tomlplusplus", "--provider", "xxhash",
                                       "--provider", "libyuv", "--cmake-args", mode, "--json"]))
            if (selection["sdk_manifest_sha256"] != identity or
                    {p["family"]:(p["version"],p["profile"]) for p in selection["packages"]} !=
                    {"tomlplusplus":("3.5.3","common"),"xxhash":("0.8.4",mode),"libyuv":("2000",mode)}):
                raise ValueError("Versions ou profils CMake différents")
            run(["cmake", "--preset", mode, *selection["args"]])
            run(["cmake", "--build", "--preset", mode, "--parallel", "2"])
            output = run(["cmake", "--build", "--preset", mode])
            if "no work to do" not in output:
                raise ValueError("Le second build n'est pas incrémental")
            executable = app / "build" / mode / "MediaApp"
            symbols = run([f"llvm-nm-{major}", "--defined-only", str(executable)])
            for symbol in ("XXH64", "I420ToNV12"):
                if not any(line.endswith(" "+symbol) for line in symbols.splitlines()):
                    raise ValueError(f"{symbol} absent de la liaison réelle")
            print(f"PASS {mode}: ELF {executable.stat().st_size} octets, xxHash/libyuv liés, zéro action Ninja", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    try:
        qualify(parser.parse_args().sdk)
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        parser.exit(1, f"Qualification refusée : {error}\n")
