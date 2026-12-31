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
read -r version commit sha notice sdksha < <(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(*(j[k] for k in ("version","commit","sha256","license_sha256","sdk_manifest_sha256")))' "$toolchain/libmodplug.lock.json")
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
# A native build uses the host compiler and never links the target SDK.
case "$mode" in
 host) ;;
 debug|release) printf '%s  %s\n' "$sdksha" "$sdk/sdk-manifest.json" | sha256sum -c - ;;
 *) exit 2 ;;
esac
mkdir "$out"
tar -xzf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/libmodplug-$commit"
printf '%s  %s\n' "$notice" "$src/COPYING" | sha256sum -c -
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH
case "$mode" in
 host)
   unset PS4_KIT_MODE
   args=(-DCMAKE_C_COMPILER=clang-"$major" -DCMAKE_CXX_COMPILER=clang++-"$major" -DCMAKE_BUILD_TYPE=Release)
   runtimes="-lstdc++ -lm";;
 debug|release)
   python3 -B "$toolchain/verify-orbis-sdk.py" --output "$sdk" --expect-manifest-sha256 "$sdksha"
   export PS4_KIT_MODE="$mode"
   args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}")
   runtimes="-lc++ -lc++abi -lm";;
 *) exit 2;;
esac
prefix="$out/prefix"
cmake -S "$src" -B "$out/build" -G Ninja "${args[@]}" \
  -DBUILD_SHARED_LIBS=OFF -DCMAKE_CXX_STANDARD=11 -DCMAKE_CXX_STANDARD_REQUIRED=ON \
  -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_INCLUDEDIR=include "-DCMAKE_INSTALL_PREFIX=$prefix"
cmake --build "$out/build" --parallel "${JOBS:-4}"
cmake --install "$out/build"
test -s "$prefix/lib/libmodplug.a"
test -s "$prefix/include/libmodplug/modplug.h"
mkdir -p "$prefix/share/licenses/libmodplug" "$prefix/lib/pkgconfig" "$prefix/lib/cmake/ModPlug"
cp "$src/COPYING" "$src/AUTHORS" "$prefix/share/licenses/libmodplug/"
cp "$toolchain/libmodplug.lock.json" "$prefix/share/"
printf '%s\n' "$mode" > "$prefix/share/libmodplug-profile"
if [[ $mode != host ]]; then printf '%s\n' "$sdksha" > "$prefix/share/sdk-manifest.sha256"; fi
cat > "$prefix/lib/pkgconfig/libmodplug.pc" <<'PC'
prefix=${pcfiledir}/../..
libdir=${prefix}/lib
includedir=${prefix}/include
Name: libmodplug
Description: Tracker module decoder
Version: 0.8.9.2
Libs: -L${libdir} -lmodplug
Cflags: -I${includedir} -DMODPLUG_STATIC
PC
printf 'Libs.private: %s\n' "$runtimes" >> "$prefix/lib/pkgconfig/libmodplug.pc"
cp "$toolchain/ModPlugConfig.cmake" "$prefix/lib/cmake/ModPlug/"
cat > "$out/version.cmake" <<CMAKE
include(CMakePackageConfigHelpers)
write_basic_package_version_file("$prefix/lib/cmake/ModPlug/ModPlugConfigVersion.cmake" VERSION $version COMPATIBILITY ExactVersion)
CMAKE
cmake -P "$out/version.cmake"
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
(cd "$prefix"; test -z "$(find . -type l -print -quit)"
 test -z "$(find . -name '*.so*' -print -quit)"
 find . -type f ! -path './share/libmodplug-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/libmodplug-artifacts.sha256)
