#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 6 ] || { echo "Usage : $0 MODE SDK ARCHIVE UTFCPP ZLIB OUTPUT" >&2; exit 2; }
mode=$1 sdk=$2 archive=$(realpath -e "$3") utf=$(realpath -e "$4") zlib=$(realpath -e "$5") out=$6
toolchain=$(cd "$(dirname "$0")" && pwd)
for path in "$sdk" "$archive" "$utf" "$zlib" "$out"; do [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || exit 2; done
test ! -e "$out"
read -r version sha lgpl mpl <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["version"],j["sha256"],j["lgpl_sha256"],j["mpl_sha256"])' "$toolchain/taglib.lock.json")"
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
grep -Fx header-only "$utf/share/utfcpp-profile"
(cd "$utf"; sha256sum --quiet -c share/utfcpp-artifacts.sha256)
mkdir "$out"
if [ "$mode" != host ]; then
    sha256sum "$sdk/sdk-manifest.json" | cut -d' ' -f1 > "$out/sdk-manifest.sha256"
    python3 -B "$toolchain/verify-orbis-sdk.py" --output "$sdk" --expect-manifest-sha256 "$(cat "$out/sdk-manifest.sha256")"
fi
bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib" > "$out/zlib-identity"
grep -Fx 'version 1.4' "$out/zlib-identity"
sha256sum "$utf/share/utfcpp-artifacts.sha256" | cut -d' ' -f1 > "$out/utfcpp-manifest"
tar -xzf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/taglib-$version"
printf '%s  %s\n' "$lgpl" "$src/COPYING.LGPL" "$mpl" "$src/COPYING.MPL" | sha256sum -c -
# Adapter uniquement le fournisseur Orbis ; l’hôte reste identique à l’amont.
if [ "$mode" != host ]; then
    patch --batch --forward --fuzz=0 -p1 -d "$src" < "$toolchain/taglib-orbis-diagnostics.patch"
fi
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
case "$mode" in
 host) unset PS4_KIT_MODE; args=(-DCMAKE_C_COMPILER=clang-${llvm_major} -DCMAKE_CXX_COMPILER=clang++-${llvm_major} -DCMAKE_BUILD_TYPE=Release);;
 debug|release) test "$zlib" = "$(realpath "$sdk")"; export PS4_KIT_MODE="$mode"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
cmake -S "$src" -B "$out/build" -G Ninja "${args[@]}" \
    -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTING=OFF -DBUILD_EXAMPLES=OFF -DBUILD_BINDINGS=ON \
    -DWITH_APE=ON -DWITH_ASF=ON -DWITH_DSF=ON -DWITH_MATROSKA=ON -DWITH_MOD=ON -DWITH_MP4=ON -DWITH_RIFF=ON -DWITH_SHORTEN=ON -DWITH_TRUEAUDIO=ON -DWITH_VORBIS=ON \
    -DWITH_ZLIB=ON -DCMAKE_REQUIRE_FIND_PACKAGE_ZLIB=ON -DZLIB_USE_STATIC_LIBS=ON "-DZLIB_LIBRARY=$zlib/lib/libz.a" "-DZLIB_INCLUDE_DIR=$zlib/include" \
    -DCMAKE_REQUIRE_FIND_PACKAGE_utf8cpp=ON "-Dutf8cpp_DIR=$utf/share/utf8cpp/cmake" \
    -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_INCLUDEDIR=include "-DCMAKE_INSTALL_PREFIX=$out/prefix"
grep -Fx "ZLIB_LIBRARY:UNINITIALIZED=$zlib/lib/libz.a" "$out/build/CMakeCache.txt" || grep -Fx "ZLIB_LIBRARY:FILEPATH=$zlib/lib/libz.a" "$out/build/CMakeCache.txt"
grep -Fx "utf8cpp_DIR:UNINITIALIZED=$utf/share/utf8cpp/cmake" "$out/build/CMakeCache.txt" || grep -Fx "utf8cpp_DIR:PATH=$utf/share/utf8cpp/cmake" "$out/build/CMakeCache.txt"
grep -E '^#define[[:space:]]+HAVE_ZLIB[[:space:]]+1$' "$out/build/config.h"
cmake --build "$out/build" --parallel "${JOBS:-2}"
cmake --install "$out/build"
if [ "$mode" != host ]; then
    python3 -B "$toolchain/verify-orbis-sdk.py" --output "$sdk" --expect-manifest-sha256 "$(cat "$out/sdk-manifest.sha256")"
fi
test -s "$out/prefix/lib/libtag.a"
test -s "$out/prefix/lib/libtag_c.a"
