#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 4 ] || { echo "Usage : $0 MODE SDK PREFIX CREATE_FSELF" >&2; exit 2; }
mode=$1 sdk=$(realpath -e "$2") prefix=$(realpath -e "$3") fself=$4
toolchain=$(cd "$(dirname "$0")" && pwd)
python3 -B - "$mode" "$sdk" "$prefix" <<'PY'
import hashlib,json,subprocess,sys
from pathlib import Path
mode,sdk,prefix=sys.argv[1:]
sdk,prefix=Path(sdk),Path(prefix)
def sha(p): return hashlib.sha256(p.read_bytes()).hexdigest()
for name in ("ogg","vorbis","opus","opusfile","flac"):
 root=prefix/name
 manifest=root/"share"/(name+"-artifacts.sha256")
 subprocess.run(["sha256sum","--quiet","-c",str(manifest)],cwd=root,check=True)
 identity=json.loads((root/"share"/(name+"-identity.json")).read_text())
 assert identity["profile"]==mode and identity["sdk_manifest_sha256"]==sha(sdk/"sdk-manifest.json")
 for dep,digest in identity["dependencies"].items():
  assert sha(prefix/dep/"share"/(dep+"-artifacts.sha256"))==digest
PY
export PKG_CONFIG_LIBDIR="$prefix/ogg/lib/pkgconfig:$prefix/vorbis/lib/pkgconfig:$prefix/opus/lib/pkgconfig:$prefix/opusfile/lib/pkgconfig:$prefix/flac/lib/pkgconfig"
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
for entry in 'ogg 1.3.6' 'vorbis 1.3.7' 'vorbisenc 1.3.7' 'vorbisfile 1.3.7' 'opus 1.6.1' 'opusfile 0.12' 'flac 1.5.0' 'flac++ 1.5.0'; do
 read -r pc version <<<"$entry"; pkg-config --exact-version="$version" "$pc"
done
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
case "$mode" in
 host) unset PS4_KIT_MODE; cc=clang-${llvm_major}; cxx=clang++-${llvm_major}; args=(-DCMAKE_C_COMPILER=clang-${llvm_major} -DCMAKE_CXX_COMPILER=clang++-${llvm_major});;
 debug|release) export PS4_KIT_MODE="$mode"; cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
check() {
 local trace=$1 exe=$2 kind=$3 spec selected
 local expected=("$prefix/ogg/lib/libogg.a" "$prefix/flac/lib/libFLAC.a")
 if [ "$kind" = flacxx ]; then expected+=("$prefix/flac/lib/libFLAC++.a")
 else expected+=("$prefix/opus/lib/libopus.a" "$prefix/opusfile/lib/libopusfile.a" "$prefix/vorbis/lib/libvorbis.a" "$prefix/vorbis/lib/libvorbisenc.a" "$prefix/vorbis/lib/libvorbisfile.a"); fi
 for spec in "${expected[@]}"; do
  selected=$(grep -m1 -F "/$(basename "$spec")" "$trace" | sed 's/(.*$//')
  test "$(realpath "$selected")" = "$spec"
 done
 if [ "$mode" = host ]; then "$exe"
 else
  if grep -F 'libstdc++' "$trace"; then return 1; fi
  OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$exe" -out="$exe.oelf" --eboot "$exe.eboot" --paid 0x3800000000000055 >/dev/null
  cmake -DOELF="$exe.oelf" -P "$sdk/cmake/check-oelf.cmake"
  python3 -B "$toolchain/check-oelf-dynamic.py" "$exe.oelf"
 fi
}
read -r -a cflags <<<"$(pkg-config --static --cflags opusfile vorbisfile vorbisenc flac)"
read -r -a libs <<<"$(pkg-config --static --libs opusfile vorbisfile vorbisenc flac)"
"$cc" -std=c17 -Wall -Wextra -Werror "${cflags[@]}" "$toolchain/test-xiph-audio.c" -Wl,-t "${libs[@]}" -o "$tmp/c" >"$tmp/c.trace" 2>&1 || { cat "$tmp/c.trace"; exit 1; }
check "$tmp/c.trace" "$tmp/c" all
"$cxx" -std=c++17 -Wall -Wextra -Werror "${cflags[@]}" -x c++ "$toolchain/test-xiph-audio.c" -Wl,-t "${libs[@]}" -o "$tmp/cxx" >"$tmp/cxx.trace" 2>&1 || { cat "$tmp/cxx.trace"; exit 1; }
check "$tmp/cxx.trace" "$tmp/cxx" all
read -r -a cflags <<<"$(pkg-config --static --cflags flac++)"
read -r -a libs <<<"$(pkg-config --static --libs flac++)"
"$cxx" -std=c++17 -Wall -Wextra -Werror "${cflags[@]}" "$toolchain/test-xiph-flacxx.cpp" -Wl,-t "${libs[@]}" -o "$tmp/flacxx" >"$tmp/flacxx.trace" 2>&1 || { cat "$tmp/flacxx.trace"; exit 1; }
check "$tmp/flacxx.trace" "$tmp/flacxx" flacxx
mkdir "$tmp/consumer"
cp "$toolchain/test-xiph-audio.c" "$toolchain/test-xiph-flacxx.cpp" "$tmp/consumer/"
cat >"$tmp/consumer/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(xiph_consumer C CXX)
find_package(Ogg 1.3.6 EXACT CONFIG REQUIRED PATHS "${XIPH_OGG_ROOT}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
find_package(Opus 1.6.1 EXACT CONFIG REQUIRED PATHS "${XIPH_OPUS_ROOT}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
find_package(OpusFile 0.12 EXACT CONFIG REQUIRED PATHS "${XIPH_OPUSFILE_ROOT}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
find_package(Vorbis 1.3.7 EXACT CONFIG REQUIRED PATHS "${XIPH_VORBIS_ROOT}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
find_package(FLAC 1.5.0 EXACT CONFIG REQUIRED PATHS "${XIPH_FLAC_ROOT}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe test-xiph-audio.c)
add_executable(flacxx test-xiph-flacxx.cpp)
target_compile_features(probe PRIVATE c_std_17)
target_compile_features(flacxx PRIVATE cxx_std_17)
target_link_libraries(probe PRIVATE OpusFile::opusfile Vorbis::vorbisfile Vorbis::vorbisenc FLAC::FLAC)
target_link_libraries(flacxx PRIVATE FLAC::FLAC++)
target_link_options(probe PRIVATE -Wl,-t)
target_link_options(flacxx PRIVATE -Wl,-t)
CMAKE
cmake -G Ninja -S "$tmp/consumer" -B "$tmp/build" "${args[@]}" \
 "-DXIPH_OGG_ROOT=$prefix/ogg" "-DXIPH_OPUS_ROOT=$prefix/opus" "-DXIPH_OPUSFILE_ROOT=$prefix/opusfile" \
 "-DXIPH_VORBIS_ROOT=$prefix/vorbis" "-DXIPH_FLAC_ROOT=$prefix/flac"
cmake --build "$tmp/build" --target probe >"$tmp/cmake-c.trace" 2>&1 || { cat "$tmp/cmake-c.trace"; exit 1; }
check "$tmp/cmake-c.trace" "$tmp/build/probe" all
cmake --build "$tmp/build" --target flacxx >"$tmp/cmake-cxx.trace" 2>&1 || { cat "$tmp/cmake-cxx.trace"; exit 1; }
check "$tmp/cmake-cxx.trace" "$tmp/build/flacxx" flacxx
echo "Xiph $mode C/C++/CMake, Opusfile local, FLAC++ : PASS"
