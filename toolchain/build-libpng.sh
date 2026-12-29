#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 4 ] || [ "$#" = 5 ] || { echo "Usage : $0 MODE SDK ARCHIVE OUTPUT [HOST_ZLIB_PREFIX]" >&2; exit 2; }
mode=$1 sdk=$2 archive=$(realpath -e "$3") out=$4
toolchain=$(cd "$(dirname "$0")" && pwd)
case "$mode" in
 host) [ "$#" = 5 ] || exit 2; zlib=$(realpath -e "$5"); unset PS4_KIT_MODE
       args=(-DCMAKE_C_COMPILER=clang-${llvm_major} -DCMAKE_BUILD_TYPE=Release);;
 debug|release) [ "$#" = 4 ] || exit 2; zlib=$(realpath -e "$sdk"); export PS4_KIT_MODE="$mode"
       args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
test ! -e "$out"
read -r version sha notice <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["version"],j["sha256"],j["license_sha256"])' "$toolchain/libpng.lock.json")"
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
mkdir "$out"
bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib" > "$out/zlib-identity"
tar -xJf "$archive" -C "$out" --no-same-owner --no-same-permissions
source="$out/libpng-$version"
printf '%s  %s\n' "$notice" "$source/LICENSE" | sha256sum -c -
python3 -B - "$toolchain/libpng.lock.json" "$source" <<'PY'
import hashlib,json,sys
from pathlib import Path
for name,expected in json.loads(Path(sys.argv[1]).read_text())["notice_sha256"].items():
    if hashlib.sha256((Path(sys.argv[2])/name).read_bytes()).hexdigest()!=expected:
        raise SystemExit("Notice libpng différente : "+name)
PY
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
export PKG_CONFIG_LIBDIR="$zlib/lib/pkgconfig"
cmake -G Ninja -S "$source" -B "$out/build" "${args[@]}" \
    -DPNG_SHARED=OFF -DPNG_STATIC=ON -DPNG_TESTS=OFF -DPNG_TOOLS=OFF -DPNG_FRAMEWORK=OFF \
    -DPNG_DEBUG_POSTFIX= -DPNG_HARDWARE_OPTIMIZATIONS=ON -DPNG_INTEL_SSE=on \
    -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DZLIB_USE_STATIC_LIBS=ON \
    "-DZLIB_ROOT=$zlib" "-DZLIB_LIBRARY_RELEASE=$zlib/lib/libz.a" "-DZLIB_LIBRARY_DEBUG=$zlib/lib/libz.a" \
    "-DZLIB_INCLUDE_DIR=$zlib/include"
cmake --build "$out/build" --target png_static --parallel "${JOBS:-2}"
grep -F 'filter_sse2_intrinsics.c' "$out/build/compile_commands.json" >/dev/null
grep -F -- '-DPNG_INTEL_SSE_OPT=1' "$out/build/compile_commands.json" >/dev/null
"$toolchain/package-libpng.sh" "$mode" "$out" "$zlib"
