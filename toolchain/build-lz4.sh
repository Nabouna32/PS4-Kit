#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 4 ] || { echo "Usage : $0 MODE SDK ARCHIVE OUTPUT" >&2; exit 2; }
mode=$1 sdk=$2 archive=$(realpath -e "$3") out=$4
toolchain=$(cd "$(dirname "$0")" && pwd)
for path in "$sdk" "$archive" "$out"; do [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || exit 2; done
test ! -e "$out"
read -r version sha notice <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["version"],j["sha256"],j["license_sha256"])' "$toolchain/lz4.lock.json")"
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
mkdir "$out"
tar -xzf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/lz4-$version"
printf '%s  %s\n' "$notice" "$src/lib/LICENSE" | sha256sum -c -
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
args=()
case "$mode" in
 host) unset PS4_KIT_MODE; type=Release; args+=(-DCMAKE_C_COMPILER=clang-${llvm_major});;
 debug|release) export PS4_KIT_MODE="$mode"; type=${mode^}; args+=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake");;
 *) exit 2;;
esac
cmake -S "$src/build/cmake" -B "$out/build" -G Ninja "${args[@]}" -DCMAKE_BUILD_TYPE="$type" \
    "-DCMAKE_INSTALL_PREFIX=$out/prefix" -DCMAKE_INSTALL_LIBDIR=lib -DBUILD_SHARED_LIBS=OFF -DBUILD_STATIC_LIBS=ON \
    -DLZ4_BUILD_CLI=OFF -DLZ4_BUILD_LEGACY_LZ4C=OFF -DLZ4_STATIC_MULTITHREAD=OFF \
    -DLZ4_BUILD_MULTITHREAD=OFF -DLZ4_SHARED_MULTITHREAD=OFF -DLZ4_POSITION_INDEPENDENT_LIB=ON -DLZ4_JCC_ERRATUM=OFF
cmake --build "$out/build" --target lz4_static --parallel "${JOBS:-2}"
cmake --install "$out/build"
prefix="$out/prefix"
test -s "$prefix/lib/liblz4.a"
test ! -d "$prefix/bin"
mkdir -p "$prefix/share/licenses/lz4"
cp "$src/lib/LICENSE" "$prefix/share/licenses/lz4/"
cp "$toolchain/lz4.lock.json" "$prefix/share/"
printf '%s\n' "$mode" > "$prefix/share/lz4-profile"
# Éviter les chemins absolus dans les métadonnées PC amont.
sed -i -e 's|^prefix=.*$|prefix=${pcfiledir}/../..|' -e 's|^libdir=.*$|libdir=${prefix}/lib|' -e 's|^includedir=.*$|includedir=${prefix}/include|' "$prefix/lib/pkgconfig/liblz4.pc"
mv "$prefix/lib/cmake/lz4/lz4Config.cmake" "$prefix/lib/cmake/lz4/lz4Config-upstream.cmake"
cp "$toolchain/lz4Config.cmake" "$prefix/lib/cmake/lz4/"
llvm-nm-${llvm_major} --defined-only --extern-only "$prefix/lib/liblz4.a" > "$out/defined-symbols.txt"
if grep -E '[[:space:]]XXH[0-9_]' "$out/defined-symbols.txt"; then exit 1; fi
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
(
 cd "$prefix"
 test -z "$(find . -type l -print -quit)"
 test -z "$(find . -type f -name '*.so*' -print -quit)"
 find . -type f ! -path './share/lz4-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/lz4-artifacts.sha256
)
