#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 2 ] || { echo "Usage : $0 ARCHIVE OUTPUT" >&2; exit 2; }
archive=$(realpath -e "$1") out=$2
toolchain=$(cd "$(dirname "$0")" && pwd)
[[ "$out" =~ ^/[a-zA-Z0-9._/-]+$ ]]
test ! -e "$out"
read -r version sha notice <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["version"],j["sha256"],j["license_sha256"])' "$toolchain/nlohmann-json.lock.json")"
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
mkdir "$out"
tar -xJf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/json"
printf '%s  %s\n' "$notice" "$src/LICENSE.MIT" | sha256sum -c -
export LC_ALL=C
unset PS4_KIT_MODE CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
cmake -S "$src" -B "$out/build" -G Ninja -DCMAKE_CXX_COMPILER=clang++-${llvm_major} \
    -DJSON_BuildTests=OFF -DJSON_CI=OFF -DJSON_Install=ON -DJSON_MultipleHeaders=ON \
    -DJSON_Diagnostics=OFF -DJSON_Diagnostic_Positions=OFF -DJSON_GlobalUDLs=ON \
    -DJSON_ImplicitConversions=ON -DJSON_DisableEnumSerialization=OFF -DJSON_LegacyDiscardedValueComparison=OFF \
    -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_DATAROOTDIR=share "-DCMAKE_INSTALL_PREFIX=$out/prefix"
cmake --install "$out/build"
prefix="$out/prefix"
diff -r "$src/include/nlohmann" "$prefix/include/nlohmann"
mkdir -p "$prefix/share/licenses/nlohmann-json" "$prefix/lib/pkgconfig"
cp "$src/LICENSE.MIT" "$prefix/share/licenses/nlohmann-json/"
cp "$toolchain/nlohmann-json.lock.json" "$prefix/share/"
printf '%s\n' header-only > "$prefix/share/nlohmann-json-profile"
# Entretenir un emplacement canonique sans doublon ; le PC amont contient un prefix absolu.
mv "$prefix/share/pkgconfig/nlohmann_json.pc" "$prefix/lib/pkgconfig/"
rmdir "$prefix/share/pkgconfig"
sed -i 's|^prefix=.*$|prefix=${pcfiledir}/../..|' "$prefix/lib/pkgconfig/nlohmann_json.pc"
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/share/cmake" || true)"
(
 cd "$prefix"
 test -z "$(find . -type l -print -quit)"
 test -z "$(find . -type f \( -name '*.a' -o -name '*.so*' \) -print -quit)"
 find . -type f ! -path './share/nlohmann-json-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/nlohmann-json-artifacts.sha256
)
