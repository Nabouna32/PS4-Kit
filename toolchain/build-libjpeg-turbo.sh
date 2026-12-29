#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 4 ] || [ "$#" = 5 ] || { echo "Usage : $0 MODE SDK ARCHIVE OUT [HOST_ZLIB_PREFIX]" >&2; exit 2; }
mode=$1 sdk=$2 archive=$(realpath -e "$3") out=$4
toolchain=$(cd "$(dirname "$0")" && pwd)
case "$mode" in
 host) [ "$#" = 5 ] || exit 2; zlib=$(realpath -e "$5"); unset PS4_KIT_MODE
       args=(-DCMAKE_C_COMPILER=clang-${llvm_major} -DCMAKE_BUILD_TYPE=Release);;
 debug|release) [ "$#" = 4 ] || exit 2; zlib=$(realpath -e "$sdk"); export PS4_KIT_MODE="$mode"
       args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
for path in "$sdk" "$archive" "$out" "$zlib"; do [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || exit 2; done
test ! -e "$out"
read -r version sha nasm build <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["version"],j["sha256"],j["nasm"],j["build"])' "$toolchain/libjpeg-turbo.lock.json")"
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
test "$(nasm -v)" = "NASM version $nasm"
mkdir "$out"
"$toolchain/check-zlib-provider.sh" "$mode" "$zlib" >"$out/zlib-identity"
grep -Fx 'version 1.4' "$out/zlib-identity"
tar -xzf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/libjpeg-turbo-$version"
python3 -B - "$toolchain/libjpeg-turbo.lock.json" "$src" <<'PY'
import hashlib,json,sys
from pathlib import Path
for name,expected in json.loads(Path(sys.argv[1]).read_text())["notice_sha256"].items():
    if hashlib.sha256((Path(sys.argv[2])/name).read_bytes()).hexdigest()!=expected:
        raise SystemExit("Notice libjpeg-turbo différente : "+name)
PY
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH
export PKG_CONFIG_LIBDIR="$zlib/lib/pkgconfig"
cmake -S "$src" -B "$out/build" -G Ninja "${args[@]}" \
    -DENABLE_SHARED=OFF -DENABLE_STATIC=ON -DWITH_TURBOJPEG=ON -DWITH_SIMD=ON -DREQUIRE_SIMD=ON \
    -DWITH_JPEG7=OFF -DWITH_JPEG8=OFF -DWITH_ARITH_DEC=ON -DWITH_ARITH_ENC=ON \
    -DWITH_TOOLS=OFF -DWITH_TESTS=OFF -DWITH_FUZZ=OFF -DWITH_SYSTEM_SPNG=OFF -DWITH_SYSTEM_ZLIB=ON \
    -DCMAKE_ASM_NASM_COMPILER="$(command -v nasm)" -DCMAKE_ASM_NASM_OBJECT_FORMAT=elf64 \
    -DZLIB_USE_STATIC_LIBS=ON "-DZLIB_ROOT=$zlib" "-DZLIB_LIBRARY_RELEASE=$zlib/lib/libz.a" "-DZLIB_LIBRARY_DEBUG=$zlib/lib/libz.a" "-DZLIB_INCLUDE_DIR=$zlib/include" \
    -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_INCLUDEDIR=include "-DCMAKE_INSTALL_PREFIX=$out/prefix" "-DBUILD=$build"
cmake --build "$out/build" --parallel "${JOBS:-2}"
cmake --install "$out/build"
test -s "$out/prefix/lib/libjpeg.a"
test -s "$out/prefix/lib/libturbojpeg.a"
