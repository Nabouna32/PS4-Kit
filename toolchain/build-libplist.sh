#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 4 ] || { echo "Usage : $0 MODE SDK ARCHIVE OUT" >&2; exit 2; }
mode=$1 sdk=$2 archive=$(realpath -e "$3") out=$4
toolchain=$(cd "$(dirname "$0")" && pwd)
for path in "$sdk" "$archive" "$out"; do [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || exit 2; done
test ! -e "$out"
read -r version sha notice lesser <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["version"],j["sha256"],j["copying_sha256"],j["license_sha256"])' "$toolchain/libplist.lock.json")"
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
mkdir "$out"
tar -xjf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/libplist-$version"
printf '%s  %s\n%s  %s\n' "$notice" "$src/COPYING" "$lesser" "$src/COPYING.LESSER" | sha256sum -c -
patch --fuzz=0 -p1 -d "$src" < "$toolchain/libplist-2.9.1-entropy.patch"
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
args=()
case "$mode" in
 host) unset PS4_KIT_MODE; type=Release; args+=(-DCMAKE_C_COMPILER=clang-${llvm_major} -DCMAKE_CXX_COMPILER=clang++-${llvm_major});;
 debug|release) export PS4_KIT_MODE="$mode"; type=${mode^}; args+=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake");;
 *) exit 2;;
esac
cmake -S "$src" -B "$out/build" -G Ninja "${args[@]}" -DCMAKE_BUILD_TYPE="$type" \
    "-DCMAKE_INSTALL_PREFIX=$out/prefix" -DCMAKE_INSTALL_LIBDIR=lib -DBUILD_SHARED_LIBS=OFF -DBUILD_STATIC_LIBS=ON \
    -DBUILD_TOOLS=OFF -DBUILD_CYTHON=OFF -DBUILD_FUZZERS=OFF -DENABLE_SANITIZERS=OFF -DENABLE_DEBUG=OFF
cmake --build "$out/build" --target libplist libplist++ --parallel "${JOBS:-2}"
cmake --install "$out/build"
prefix="$out/prefix"
test -s "$prefix/lib/libplist-2.0.a"
test -s "$prefix/lib/libplist++-2.0.a"
llvm-nm-${llvm_major} --undefined-only "$prefix/lib/libplist-2.0.a" > "$out/undefined-symbols.txt"
grep -E ' U getentropy$' "$out/undefined-symbols.txt"
