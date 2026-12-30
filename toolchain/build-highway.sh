#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
toolchain=$(cd "$(dirname "$0")" && pwd -P)
source "$toolchain/orbis-runtime.lock"
major="${LLVM_VERSION%%.*}"
[[ $# == 4 ]] || { echo "Usage : $0 MODE SDK ARCHIVE OUT" >&2; exit 2; }
mode=$1 sdk=$2 archive=$(realpath -e "$3") out=$4
for path in "$sdk" "$archive" "$out"; do [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || exit 2; done
[[ ! -e $out && ! -L $out ]] || { echo "Sortie existante" >&2; exit 2; }
read -r version sha notice < <(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(*(j[k] for k in ("version","sha256","license_sha256")))' "$toolchain/highway.lock.json")
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
mkdir "$out"
tar -xzf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/highway-$version"
printf '%s  %s\n' "$notice" "$src/LICENSE" | sha256sum -c -
patch -d "$src" -p1 --fuzz=0 < "$toolchain/highway-1.4.0-orbis-static.patch"
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH
case "$mode" in
 host) unset PS4_KIT_MODE; args=(-DCMAKE_C_COMPILER=clang-"$major" -DCMAKE_CXX_COMPILER=clang++-"$major" -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_FLAGS=-march=btver2);;
 debug|release) python3 -B "$toolchain/verify-orbis-sdk.py" --output "$sdk"; export PS4_KIT_MODE="$mode"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
prefix="$out/prefix"
cmake -S "$src" -B "$out/build" -G Ninja "${args[@]}" \
  -DBUILD_SHARED_LIBS=OFF -DHWY_ENABLE_CONTRIB=OFF -DHWY_ENABLE_EXAMPLES=OFF \
  -DHWY_ENABLE_TESTS=OFF -DBUILD_TESTING=OFF -DHWY_ENABLE_INSTALL=ON \
  -DHWY_CMAKE_HEADER_ONLY=OFF -DHWY_TEST_STANDALONE=ON -DCMAKE_INSTALL_LIBDIR=lib \
  -DCMAKE_INSTALL_INCLUDEDIR=include "-DCMAKE_INSTALL_PREFIX=$prefix"
cmake --build "$out/build" --target hwy --parallel "${JOBS:-4}"
cmake --install "$out/build"
test -s "$prefix/lib/libhwy.a"
mkdir -p "$prefix/share/licenses/highway"
cp "$src/LICENSE" "$prefix/share/licenses/highway/"
cp "$toolchain/highway.lock.json" "$prefix/share/"
printf '%s\n' "$mode" > "$prefix/share/highway-profile"
if [[ $mode != host ]]; then sha256sum "$sdk/sdk-manifest.json" | cut -d' ' -f1 > "$prefix/share/sdk-manifest.sha256"; fi
pc="$prefix/lib/pkgconfig/libhwy.pc"
sed -i 's|^prefix=.*$|prefix=${pcfiledir}/../..|' "$pc"
test "$(grep -c '^prefix=' "$pc")" = 1
grep -Fq 'HWY_COMPILE_ONLY_STATIC=1' "$prefix/lib/cmake/hwy/hwy-config.cmake"
grep -Fq 'HWY_BASELINE_TARGETS=HWY_SSE4' "$pc"
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
(cd "$prefix"; test -z "$(find . -type l -print -quit)"
 test -z "$(find . -name '*.so*' -print -quit)"
 test "$(find lib -name '*.a' -printf '%f\n')" = libhwy.a
 find . -type f ! -path './share/highway-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/highway-artifacts.sha256)
