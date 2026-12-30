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
read -r version sha notice patents patch_sha < <(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(*(j[k] for k in ("version","sha256","license_sha256","patents_sha256","patch_sha256")))' "$toolchain/libyuv.lock.json")
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
mkdir "$out"
mkdir "$out/source"
tar -xzf "$archive" -C "$out/source" --no-same-owner --no-same-permissions
src="$out/source"
printf '%s  %s\n' "$notice" "$src/LICENSE" "$patents" "$src/PATENTS" | sha256sum -c -
grep -Fx "#define LIBYUV_VERSION $version" "$src/include/libyuv/version.h"
printf '%s  %s\n' "$patch_sha" "$toolchain/libyuv-2000-static-only.patch" | sha256sum -c -
patch -d "$src" -p1 --fuzz=0 < "$toolchain/libyuv-2000-static-only.patch"
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH
case "$mode" in
 host) unset PS4_KIT_MODE; args=(-DCMAKE_C_COMPILER=clang-"$major" -DCMAKE_CXX_COMPILER=clang++-"$major" -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS=-march=btver2 -DCMAKE_CXX_FLAGS=-march=btver2);;
 debug|release) python3 -B "$toolchain/verify-orbis-sdk.py" --output "$sdk"; export PS4_KIT_MODE="$mode"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
cmake -S "$src" -B "$out/build" -G Ninja "${args[@]}" -DUNIT_TEST=OFF -DLIBYUV_DISABLE_JPEG=ON -DLIBYUV_STATIC_ONLY=ON
# La cible statique amont seule ; aucune bibliothèque partagée, aucun outil.
cmake --build "$out/build" --target yuv --parallel "${JOBS:-4}"
prefix="$out/prefix"
mkdir -p "$prefix/lib/pkgconfig" "$prefix/lib/cmake/libyuv" "$prefix/share/licenses/libyuv"
cp "$out/build/libyuv.a" "$prefix/lib/"
cp -a "$src/include" "$prefix/"
cp "$src/LICENSE" "$src/PATENTS" "$prefix/share/licenses/libyuv/"
cp "$toolchain/libyuv.lock.json" "$prefix/share/"
printf '%s\n' "$mode" > "$prefix/share/libyuv-profile"
if [[ $mode != host ]]; then sha256sum "$sdk/sdk-manifest.json" | cut -d' ' -f1 > "$prefix/share/sdk-manifest.sha256"; fi
cat > "$prefix/lib/pkgconfig/libyuv.pc" <<'EOF'
prefix=${pcfiledir}/../..
libdir=${prefix}/lib
includedir=${prefix}/include
Name: libyuv
Description: YUV conversion, scaling and rotation (static, no JPEG)
Version: 2000
Libs: -L${libdir} -lyuv
Cflags: -I${includedir}
EOF
cat > "$prefix/lib/cmake/libyuv/libyuv-config.cmake" <<'EOF'
if(NOT TARGET libyuv::yuv)
  get_filename_component(_libyuv_root "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
  add_library(libyuv::yuv STATIC IMPORTED)
  set_target_properties(libyuv::yuv PROPERTIES
    IMPORTED_LOCATION "${_libyuv_root}/lib/libyuv.a"
    INTERFACE_INCLUDE_DIRECTORIES "${_libyuv_root}/include")
  unset(_libyuv_root)
endif()
EOF
cat > "$prefix/lib/cmake/libyuv/libyuv-config-version.cmake" <<'EOF'
set(PACKAGE_VERSION "2000")
if(PACKAGE_FIND_VERSION STREQUAL PACKAGE_VERSION)
  set(PACKAGE_VERSION_COMPATIBLE TRUE)
  set(PACKAGE_VERSION_EXACT TRUE)
else()
  set(PACKAGE_VERSION_COMPATIBLE FALSE)
endif()
EOF
(cd "$prefix"; test -z "$(find . -type l -print -quit)"
 test -z "$(find . -name '*.so*' -print -quit)"
 test "$(find lib -name '*.a' -printf '%f\n')" = libyuv.a
 find . -type f ! -path './share/libyuv-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/libyuv-artifacts.sha256)
