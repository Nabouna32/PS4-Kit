#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
{ [ "$#" = 5 ] || { [ "$#" = 6 ] && [ "$6" = --qualify-consumer-sdk ]; }; } || { echo "Usage : $0 MODE SDK PREFIX XIPH_ROOT CREATE_FSELF [--qualify-consumer-sdk]" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$(realpath -e "$3") xiph=$(realpath -e "$4") fself=$5
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$prefix/share/libopusenc-profile"
(cd "$prefix"; sha256sum --quiet -c share/libopusenc-artifacts.sha256)
if [ "$#" = 6 ]; then
    test "$xiph" = "$(dirname "$sdk")/ps4-kit-xiph/active/$mode"
    python3 -B "$toolchain/codec-active-provider.py" "$sdk" libopusenc "$mode" "$prefix"
else
python3 -B - "$mode" "$sdk" "$prefix" "$xiph" <<'PY'
import json,sys,hashlib,subprocess
from pathlib import Path
mode,sdk,prefix,xiph=sys.argv[1:]
sdk,prefix,xiph=map(Path,(sdk,prefix,xiph))
def sha(p): return hashlib.sha256(p.read_bytes()).hexdigest()
for name in ("ogg","opus","opusfile"):
 root=xiph/name
 manifest=root/"share"/(name+"-artifacts.sha256")
 subprocess.run(["sha256sum","--quiet","-c",str(manifest)],cwd=root,check=True)
 identity=json.loads((root/"share"/(name+"-identity.json")).read_text())
 assert identity["profile"]==mode and identity["sdk_manifest_sha256"]==sha(sdk/"sdk-manifest.json")
 for dep,expected in identity["dependencies"].items():
  assert sha(xiph/dep/"share"/(dep+"-artifacts.sha256"))==expected
assert sha(xiph/"opus/share/opus-artifacts.sha256")==(prefix/"share/libopusenc-opus.identity").read_text().strip()
PY
fi
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$xiph/opus/lib/pkgconfig:$xiph/opusfile/lib/pkgconfig:$xiph/ogg/lib/pkgconfig"
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
pkg-config --exact-version=0.3 libopusenc
pkg-config --exact-version=1.6.1 opus
pkg-config --exact-version=0.12 opusfile
pkg-config --exact-version=1.3.6 ogg
read -r -a cflags <<<"$(pkg-config --static --cflags libopusenc opusfile)"
read -r -a libs <<<"$(pkg-config --static --libs libopusenc opusfile)"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
case "$mode" in
 host) unset PS4_KIT_MODE; cc=clang-${llvm_major}; cxx=clang++-${llvm_major}; args=(-DCMAKE_C_COMPILER=clang-${llvm_major});;
 debug|release) export PS4_KIT_MODE="$mode"; cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
check() {
 local trace=$1 exe=$2 spec selected
 for spec in "$prefix/lib/libopusenc.a" "$xiph/opus/lib/libopus.a" "$xiph/opusfile/lib/libopusfile.a" "$xiph/ogg/lib/libogg.a"; do
  selected=$(grep -m1 -F "/$(basename "$spec")" "$trace" | sed 's/(.*$//')
  test "$(realpath "$selected")" = "$spec"
 done
 if [ "$mode" = host ]; then "$exe"
 else
  OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$exe" -out="$exe.oelf" --eboot "$exe.eboot" --paid 0x3800000000000055 >/dev/null
  cmake -DOELF="$exe.oelf" -P "$sdk/cmake/check-oelf.cmake"
  python3 -B "$toolchain/check-oelf-dynamic.py" "$exe.oelf"
 fi
}
"$cc" -std=c17 -Wall -Wextra -Werror "${cflags[@]}" "$toolchain/test-libopusenc.c" -Wl,-t "${libs[@]}" -o "$tmp/c" >"$tmp/c.trace" 2>&1 || { cat "$tmp/c.trace"; exit 1; }
check "$tmp/c.trace" "$tmp/c"
"$cxx" -std=c++17 -Wall -Wextra -Werror "${cflags[@]}" -x c++ "$toolchain/test-libopusenc.c" -Wl,-t "${libs[@]}" -o "$tmp/cxx" >"$tmp/cxx.trace" 2>&1 || { cat "$tmp/cxx.trace"; exit 1; }
check "$tmp/cxx.trace" "$tmp/cxx"
mkdir "$tmp/consumer"
cp "$toolchain/test-libopusenc.c" "$tmp/consumer/"
cat >"$tmp/consumer/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(opusenc_consumer C)
find_package(OpusEnc 0.3 EXACT CONFIG REQUIRED PATHS "${OPUSENC_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
find_package(OpusFile 0.12 EXACT CONFIG REQUIRED PATHS "${XIPH_OPUSFILE_ROOT}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe test-libopusenc.c)
target_link_libraries(probe PRIVATE OpusEnc::opusenc OpusFile::opusfile)
target_link_options(probe PRIVATE -Wl,-t)
CMAKE
cmake -G Ninja -S "$tmp/consumer" -B "$tmp/build" "${args[@]}" \
 "-DOPUSENC_PREFIX=$prefix" "-DOPUSENC_OPUS_ROOT=$xiph/opus" "-DXIPH_OPUS_ROOT=$xiph/opus" \
 "-DXIPH_OGG_ROOT=$xiph/ogg" "-DXIPH_OPUSFILE_ROOT=$xiph/opusfile"
cmake --build "$tmp/build" >"$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace"; exit 1; }
check "$tmp/cmake.trace" "$tmp/build/probe"
echo "Opusenc $mode C/C++/CMake : PASS"
