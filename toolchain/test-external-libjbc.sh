#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Test du contrat CMake avec une archive factice inoffensive, pas de libjbc réelle.
set -euo pipefail
kit="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd -P)"
sdk="$(realpath -e -- "${1:?Indiquer le SDK LLVM 22}")"
tmp="$(mktemp -d)"
trap 'rm -rf -- "$tmp"' EXIT
export PS4_KIT_MODE=debug
mkdir "$tmp/fixture" "$tmp/src"
printf '%s\n' 'int ps4kit_fixture(void);' > "$tmp/fixture/libjbc.h"
printf '%s\n' 'int ps4kit_fixture(void) { return 42; }' > "$tmp/fixture/fixture.c"
"$sdk/bin/ps4-kit-cc" -c "$tmp/fixture/fixture.c" -o "$tmp/fixture/fixture.o"
llvm-ar-22 rcs "$tmp/fixture/libjbc.a" "$tmp/fixture/fixture.o"
printf '%s\n' '#include <libjbc.h>' 'int main(void) { return ps4kit_fixture() != 42; }' > "$tmp/src/main.c"
cat > "$tmp/src/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.22)
project(external_fixture C)
include("${KIT_MODULE}")
add_executable(probe main.c)
target_link_libraries(probe PRIVATE PS4Kit::LibJbc)
CMAKE
args=(-G Ninja -S "$tmp/src" "-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake"
      -DCMAKE_BUILD_TYPE=Debug "-DKIT_MODULE=$kit/toolchain/PS4KitLibJbc.cmake"
      "-DPS4_KIT_LIBJBC_HEADER=$tmp/fixture/libjbc.h"
      "-DPS4_KIT_LIBJBC_ARCHIVE=$tmp/fixture/libjbc.a"
      "-DPS4_KIT_LIBJBC_HEADER_SHA256=$(sha256sum "$tmp/fixture/libjbc.h" | cut -d' ' -f1)"
      "-DPS4_KIT_LIBJBC_ARCHIVE_SHA256=$(sha256sum "$tmp/fixture/libjbc.a" | cut -d' ' -f1)")
cmake "${args[@]}" -B "$tmp/build"
cmake --build "$tmp/build"
llvm-nm-22 --defined-only "$tmp/build/probe" | grep ' T ps4kit_fixture$'
if cmake "${args[@]}" -B "$tmp/missing" -DPS4_KIT_LIBJBC_HEADER= >"$tmp/missing.log" 2>&1; then
  echo "En-tête absent accepté" >&2; exit 1
fi
grep -F 'PS4_KIT_LIBJBC_HEADER doit' "$tmp/missing.log"
printf '\n' >> "$tmp/fixture/libjbc.h"
if cmake --build "$tmp/build" >"$tmp/tampered.log" 2>&1; then
  echo "En-tête altéré accepté" >&2; exit 1
fi
grep -F 'Empreinte externe incorrecte' "$tmp/tampered.log"
echo "Contrat externe vérifié avec une fixture Orbis (pas libjbc)"
