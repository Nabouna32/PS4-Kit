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
read -r version sha notice <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["version"],j["sha256"],j["license_sha256"])' "$toolchain/lcms2.lock.json")"
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
mkdir "$out"
tar -xzf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/lcms2-$version"
printf '%s  %s\n' "$notice" "$src/LICENSE" | sha256sum -c -
patch --fuzz=0 -p1 -d "$src" < "$toolchain/lcms2-2.20-portable.patch"
patch --fuzz=0 -p1 -d "$src" < "$toolchain/lcms2-2.20-utf16-decode.patch"
patch --fuzz=0 -p1 -d "$src" < "$toolchain/lcms2-2.20-mlu-utf32.patch"
patch --fuzz=0 -p1 -d "$src" < "$toolchain/lcms2-2.20-wide-no-builtin.patch"
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
args=()
case "$mode" in
 host) unset PS4_KIT_MODE; type=Release; args+=(-DCMAKE_C_COMPILER=clang-${llvm_major});;
 debug|release) export PS4_KIT_MODE="$mode"; type=${mode^}; args+=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake");;
 *) exit 2;;
esac
cmake -S "$src" -B "$out/build" -G Ninja "${args[@]}" -DCMAKE_BUILD_TYPE="$type" \
    "-DCMAKE_INSTALL_PREFIX=$out/prefix" -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_POSITION_INDEPENDENT_CODE=ON \
    -DLCMS2_BUILD_SHARED=OFF -DLCMS2_BUILD_STATIC=ON -DLCMS2_BUILD_TOOLS=OFF -DLCMS2_BUILD_TESTS=OFF \
    -DLCMS2_WITH_THREADS=ON -DLCMS2_WITH_FASTFLOAT=OFF -DLCMS2_WITH_THREADED_PLUGIN=OFF
grep -F -- '-DHasTHREADS=1' "$out/build/build.ninja" >/dev/null
cmake --build "$out/build" --target lcms2 --parallel "${JOBS:-2}"
cmake --install "$out/build"
test -s "$out/prefix/lib/liblcms2.a"
# Les fonctions wide internes ne doivent pas dépendre de la libc native.
undefined=$(llvm-nm-${llvm_major} -u "$out/prefix/lib/liblcms2.a")
if grep -E "[[:space:]]wcslen$" <<< "$undefined" >/dev/null; then
    echo "Référence libc wcslen inattendue" >&2
    exit 1
fi
