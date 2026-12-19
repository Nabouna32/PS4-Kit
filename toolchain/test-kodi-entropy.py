#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Link both the standalone SDK and the actual Kodi Orbis random provider."""
import argparse
import hashlib
from pathlib import Path
import subprocess
import tempfile


def check(sdk, provider):
    manifest = hashlib.sha256((sdk / "sdk-manifest.json").read_bytes()).hexdigest()
    with tempfile.TemporaryDirectory() as temp:
        root = Path(temp)
        (root / "CMakeLists.txt").write_text("""cmake_minimum_required(VERSION 3.22)
project(entropy LANGUAGES C CXX)
find_package(PS4Kit CONFIG REQUIRED)
add_executable(standalone main.cpp)
add_executable(kodi main.cpp "${PROVIDER}")
target_link_libraries(kodi PRIVATE SceSysmodule)
""")
        (root / "main.cpp").write_text("""#include <sys/random.h>
int main() {
    unsigned char sample[32];
    return getrandom(sample, sizeof(sample), 0) != sizeof(sample);
}
""")
        build = root / "build"
        subprocess.run(["cmake", "-G", "Ninja", "-S", root, "-B", build,
                        f"-DCMAKE_TOOLCHAIN_FILE={sdk}/cmake/ps4-kit.cmake",
                        f"-DPS4_KIT_EXPECTED_MANIFEST_SHA256={manifest}",
                        f"-DPROVIDER={provider}", "-DCMAKE_BUILD_TYPE=Release"], check=True)
        subprocess.run(["cmake", "--build", build], check=True)
        for target, binding in (("standalone", "W"), ("kodi", "T")):
            symbols = subprocess.check_output(["llvm-nm-22", "--defined-only", "--extern-only",
                                               "--format=posix", build / target], text=True)
            actual = [line.split()[1] for line in symbols.splitlines()
                      if line.startswith("getrandom ")]
            if actual != [binding]:
                raise ValueError(f"{target}: unexpected getrandom binding {actual}")
            print(f"{target}: getrandom {binding} (link only)")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk", type=Path, required=True)
    parser.add_argument("--provider", type=Path, required=True)
    args = parser.parse_args()
    check(args.sdk.resolve(strict=True), args.provider.resolve(strict=True))
