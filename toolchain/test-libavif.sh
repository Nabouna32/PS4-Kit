#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 8 ] || { echo "Usage : $0 MODE full|decode SDK PREFIX AOM|- DAV1D CREATE_FSELF FIXTURE_DIR" >&2; exit 2; }
mode=$1 profile=$2 sdk=$(realpath -e "$3") prefix=$(realpath -e "$4") aom=$5 dav=$6 fself=$7 fixture=$(realpath -e "$8")
toolchain=$(cd "$(dirname "$0")" && pwd)
source "$toolchain/libavif-closure.sh"
avif_closure "$mode" "$profile" "$sdk" "$aom" "$dav"
grep -Fx "$mode" "$prefix/share/libavif-profile"
grep -Fx "$profile" "$prefix/share/libavif-feature-profile"
printf '%s\n' "$avif_manifest_data" | cmp - "$prefix/share/libavif-dependencies.sha256"
cmp "$toolchain/libavif.lock.json" "$prefix/share/libavif.lock.json"
(cd "$prefix"; sha256sum --quiet -c share/libavif-artifacts.sha256)
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$avif_pc"
pkg-config --exact-version=1.4.2 libavif
test "$(realpath "$(pkg-config --path libavif)")" = "$prefix/lib/pkgconfig/libavif.pc"
read -r -a cflags <<< "$(pkg-config --static --cflags libavif)"
read -r -a libs <<< "$(pkg-config --static --libs libavif)"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
llvm-nm-${llvm_major} --defined-only "$prefix/lib/libavif.a" >"$tmp/defined"
llvm-nm-${llvm_major} --undefined-only "$prefix/lib/libavif.a" >"$tmp/undefined"
if grep -E ' [Tt] (dav1d_open|aom_codec_enc_init_ver|aom_codec_dec_init_ver)$' "$tmp/defined" || grep -E ' U aom_codec_dec_init_ver$' "$tmp/undefined"; then exit 1; fi
if [ "$profile" = full ]; then
  flags=()
  grep -E ' U aom_codec_enc_init_ver$' "$tmp/undefined"
else
  flags=(-DPS4KIT_AVIF_DECODE=1)
  if grep -E ' U aom_' "$tmp/undefined"; then exit 1; fi
fi
case "$mode" in
  host) unset PS4_KIT_MODE; cc=clang-${llvm_major}; cxx=clang++-${llvm_major}; args=(-DCMAKE_C_COMPILER=clang-${llvm_major} -DCMAKE_CXX_COMPILER=clang++-${llvm_major});;
  debug|release) export PS4_KIT_MODE="$mode"; cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
  *) exit 2;;
esac
check() {
    local trace=$1 exe=$2 name selected
    local expected=("$prefix/lib/libavif.a" "$avif_dav/lib/libdav1d.a")
    if [ "$profile" = full ]; then expected+=("$avif_aom/lib/libaom.a")
    elif grep -E '/libaom[.]a(\(|$)' "$trace"; then exit 1
    fi
    for name in "${expected[@]}"; do
        selected=$(grep -m1 -F "/${name##*/}" "$trace" | sed 's/(.*$//')
        test "$(realpath "$selected")" = "$name"
    done
    if [ "$mode" = host ]; then
        local dest="$fixture"
        if [ "$profile" = full ]; then dest="$exe-fixtures"; mkdir "$dest"; fi
        "$exe" "$dest"
        if [ "$profile" = full ]; then
            for depth in 8 10 12 420; do cmp "$dest/original-$depth.avif" "$fixture/original-$depth.avif"; done
        fi
    else
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$exe" -out="$exe.oelf" --eboot "$exe.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$exe.oelf" -P "$sdk/cmake/check-oelf.cmake"
        python3 -B "$toolchain/check-oelf-dynamic.py" "$exe.oelf"
    fi
}
"$cc" -std=c17 -Wall -Wextra -Werror "${flags[@]}" "${cflags[@]}" "$toolchain/test-libavif.c" -Wl,-t "${libs[@]}" -o "$tmp/c" >"$tmp/c.trace" 2>&1 || { cat "$tmp/c.trace"; exit 1; }
check "$tmp/c.trace" "$tmp/c"
"$cxx" -std=c++17 -Wall -Wextra -Werror "${flags[@]}" "${cflags[@]}" -x c++ "$toolchain/test-libavif.c" -Wl,-t "${libs[@]}" -o "$tmp/cxx" >"$tmp/cxx.trace" 2>&1 || { cat "$tmp/cxx.trace"; exit 1; }
check "$tmp/cxx.trace" "$tmp/cxx"
mkdir "$tmp/consumer"
cp "$toolchain/test-libavif.c" "$tmp/consumer/"
cat >"$tmp/consumer/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(avif_consumer C)
find_package(libavif 1.4.2 EXACT CONFIG REQUIRED PATHS "${AVIF_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe test-libavif.c)
target_compile_features(probe PRIVATE c_std_17)
target_compile_options(probe PRIVATE -Wall -Wextra -Werror)
if(AVIF_FEATURE_PROFILE STREQUAL "decode")
  target_compile_definitions(probe PRIVATE PS4KIT_AVIF_DECODE=1)
endif()
target_link_options(probe PRIVATE -Wl,-t)
target_link_libraries(probe PRIVATE avif)
CMAKE
common=("-DAVIF_PREFIX=$prefix" "-DAVIF_DAV1D_ROOT=$avif_dav" "-DAVIF_AOM_ROOT=$avif_aom")
cmake -G Ninja -S "$tmp/consumer" -B "$tmp/build" "${args[@]}" "${common[@]}" "-DAVIF_FEATURE_PROFILE=$profile"
cmake --build "$tmp/build" >"$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace"; exit 1; }
check "$tmp/cmake.trace" "$tmp/build/probe"
if cmake -G Ninja -S "$tmp/consumer" -B "$tmp/no-profile" "${args[@]}" "${common[@]}" >"$tmp/reject.log" 2>&1; then cat "$tmp/reject.log"; exit 1; fi
grep -F 'Profil fonctionnel libavif explicite requis' "$tmp/reject.log"
if [ "$profile" = full ]; then wrong=decode; else wrong=full; fi
if cmake -G Ninja -S "$tmp/consumer" -B "$tmp/wrong-profile" "${args[@]}" "${common[@]}" "-DAVIF_FEATURE_PROFILE=$wrong" >"$tmp/reject.log" 2>&1; then cat "$tmp/reject.log"; exit 1; fi
grep -F 'Profil fonctionnel libavif explicite requis' "$tmp/reject.log"
mkdir -p "$tmp/fake-dav/share" "$tmp/fake-cmake"
cp "$avif_dav/share/dav1d-artifacts.sha256" "$tmp/fake-dav/share/"
printf '\n' >>"$tmp/fake-dav/share/dav1d-artifacts.sha256"
if cmake -G Ninja -S "$tmp/consumer" -B "$tmp/wrong-manifest" "${args[@]}" "${common[@]}" "-DAVIF_FEATURE_PROFILE=$profile" "-DAVIF_DAV1D_ROOT=$tmp/fake-dav" >"$tmp/reject.log" 2>&1; then cat "$tmp/reject.log"; exit 1; fi
grep -F 'Manifeste fournisseur libavif différent : dav1d' "$tmp/reject.log"
cp "$avif_dav/lib/cmake/dav1d/dav1dConfigVersion.cmake" "$tmp/fake-cmake/"
cat >"$tmp/fake-cmake/dav1dConfig.cmake" <<'CMAKE'
add_library(dav1d::dav1d STATIC IMPORTED)
set_target_properties(dav1d::dav1d PROPERTIES IMPORTED_LOCATION "${AVIF_PREFIX}/lib/libavif.a")
CMAKE
if cmake -G Ninja -S "$tmp/consumer" -B "$tmp/wrong-cache" "${args[@]}" "${common[@]}" "-DAVIF_FEATURE_PROFILE=$profile" "-Ddav1d_DIR=$tmp/fake-cmake" >"$tmp/reject.log" 2>&1; then cat "$tmp/reject.log"; exit 1; fi
grep -F 'Fournisseur libavif concurrent : dav1d' "$tmp/reject.log"
echo "libavif $mode $profile C/C++/CMake : PASS"
