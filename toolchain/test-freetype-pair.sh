#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 9 ] || [ "$#" = 12 ] || { echo "Usage : $0 MODE SDK FT_FINAL HB ZLIB BZIP2 PNG BROTLI CREATE_FSELF [TTF WOFF2 COLOR_TTF]" >&2; exit 2; }
mode=$1 sdk=$2 ft=$(realpath -e "$3") hb=$(realpath -e "$4") zlib=$(realpath -e "$5") bzip2=$(realpath -e "$6") png=$(realpath -e "$7") brotli=$(realpath -e "$8") fself=$9
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$ft/share/freetype-profile"
grep -Fx rich-final "$ft/share/freetype-feature-profile"
grep -Fx "$mode" "$hb/share/harfbuzz-profile"
(cd "$ft"; sha256sum --quiet -c share/freetype-artifacts.sha256)
(cd "$hb"; sha256sum --quiet -c share/harfbuzz-artifacts.sha256)
grep -Fx "$(sha256sum "$hb/share/harfbuzz-artifacts.sha256" | cut -d' ' -f1)  harfbuzz-artifacts.sha256" "$ft/share/freetype-dependencies.sha256"
python3 -B "$toolchain/freetype-header-identity.py" "$ft/include/freetype2" | cmp - "$hb/share/harfbuzz-ft-headers.sha256"
cmp "$ft/share/freetype-harfbuzz-headers.sha256" "$hb/share/harfbuzz-ft-headers.sha256"
bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib" | cmp - "$ft/share/freetype-zlib.identity"
cmp "$ft/share/freetype-zlib.identity" "$hb/share/harfbuzz-zlib.identity"
cmp "$ft/share/freetype-zlib.identity" "$png/share/libpng-zlib.identity"
for pair in "bzip2:$bzip2" "libpng:$png" "brotli:$brotli"; do
    name=${pair%%:*}; root=${pair#*:}
    grep -Fx "$mode" "$root/share/$name-profile"
    (cd "$root"; sha256sum --quiet -c "share/$name-artifacts.sha256")
    selected="$(sha256sum "$root/share/$name-artifacts.sha256" | cut -d' ' -f1)  $name-artifacts.sha256"
    grep -Fx "$selected" "$ft/share/freetype-dependencies.sha256"
    grep -Fx "$selected" "$hb/share/harfbuzz-dependencies.sha256"
done
export PKG_CONFIG_LIBDIR="$ft/lib/pkgconfig:$hb/lib/pkgconfig:$zlib/lib/pkgconfig:$bzip2/lib/pkgconfig:$png/lib/pkgconfig:$brotli/lib/pkgconfig"
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
pkg-config --exact-version=26.7.20 freetype2
test "$(realpath "$(pkg-config --path freetype2)")" = "$ft/lib/pkgconfig/freetype2.pc"
modules=(harfbuzz-vector harfbuzz-raster harfbuzz-subset)
for module in harfbuzz "${modules[@]}"; do
    pkg-config --exact-version=15.2.0 "$module"
    test "$(realpath "$(pkg-config --path "$module")")" = "$hb/lib/pkgconfig/$module.pc"
done
read -r -a cflags <<< "$(pkg-config --static --cflags freetype2 "${modules[@]}")"
read -r -a libs <<< "$(pkg-config --static --libs freetype2 "${modules[@]}")"
for i in "${!libs[@]}"; do if [ "${libs[i]}" = -lz ]; then libs[i]="$zlib/lib/libz.a"; fi; done
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
case "$mode" in
 host)
    [ "$#" = 12 ] || exit 2
    unset PS4_KIT_MODE
    cc=clang-${llvm_major}; cxx=clang++-${llvm_major}; args=(-DCMAKE_C_COMPILER=clang-${llvm_major})
    ttf=$(realpath -e "${10}"); woff2=$(realpath -e "${11}"); color=$(realpath -e "${12}")
    gzip -n -c "$ttf" > "$tmp/font.ttf.gz"
    bzip2 -c "$ttf" > "$tmp/font.ttf.bz2"
    ;;
 debug|release)
    [ "$#" = 9 ] || exit 2
    test "$zlib" = "$(realpath -e "$sdk")"
    export PS4_KIT_MODE="$mode"
    cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"
    args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}")
    ;;
 *) exit 2;;
esac
check_trace() {
    local trace=$1 probe=$2 archive selected
    for archive in "$hb/lib/libharfbuzz.a" "$hb/lib/libharfbuzz-vector.a" "$hb/lib/libharfbuzz-raster.a" "$hb/lib/libharfbuzz-subset.a" \
                   "$ft/lib/libfreetype.a" "$zlib/lib/libz.a" "$bzip2/lib/libbz2.a" "$png/lib/libpng16.a" \
                   "$brotli/lib/libbrotlidec.a" "$brotli/lib/libbrotlicommon.a"; do
        selected=$(grep -m1 -E "/${archive##*/}(\\(|$)" "$trace" | sed 's/(.*$//' || true)
        # LLD ne trace que les archives dont un membre est sélectionné.
        # Les modules spécialisés sont effectivement utilisés par le témoin HB.
        if [ -z "$selected" ] && [ "$probe" != hb ]; then
            case "${archive##*/}" in libharfbuzz-vector.a|libharfbuzz-raster.a|libharfbuzz-subset.a) continue;; esac
        fi
        test -n "$selected"
        test "$(realpath "$selected")" = "$archive"
    done
    # Aucun lien de l'archive bootstrap FT.
    test -z "$(grep -E '/[^ ]*freetype-bootstrap[^ ]*/lib/libfreetype.a' "$trace" || true)"
}
check_binary() {
    if [ "$mode" = host ]; then
        if [ "$2" = ft ]; then "$1" "$ttf" "$tmp/font.ttf.gz" "$tmp/font.ttf.bz2" "$woff2" "$color"; else "$1" "$ttf"; fi
    else
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$1" -out="$1.oelf" --eboot "$1.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$1.oelf" -P "$sdk/cmake/check-oelf.cmake"
    fi
}
for probe in ft hb autohint; do
    src="$toolchain/test-freetype-rich.c"
    if [ "$probe" = hb ]; then src="$toolchain/test-harfbuzz.c"; fi
    wrap=()
    if [ "$probe" = autohint ]; then src="$toolchain/test-freetype-harfbuzz-autohint.c"; wrap=(-Wl,--wrap=hb_shape); fi
    for lang in c cpp; do
        driver=$cc; std=c17; xlang=c
        if [ "$lang" = cpp ]; then driver=$cxx; std=c++17; xlang=c++; fi
        name="$tmp/$probe-$lang"
        "$driver" -std="$std" -Wall -Wextra -Werror -x "$xlang" "${cflags[@]}" -c "$src" -o "$name.o"
        "$driver" "$name.o" -Wl,-t "${wrap[@]}" -Wl,--start-group "${libs[@]}" -Wl,--end-group -o "$name" > "$name.trace" 2>&1 || { cat "$name.trace"; exit 1; }
        check_trace "$name.trace" "$probe"; check_binary "$name" "$probe"
    done
done
mkdir "$tmp/consumer"
cp "$toolchain/test-freetype-rich.c" "$tmp/consumer/ft.c"
cp "$toolchain/test-harfbuzz.c" "$tmp/consumer/hb.c"
cp "$toolchain/test-freetype-harfbuzz-autohint.c" "$tmp/consumer/autohint.c"
cat > "$tmp/consumer/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(freetype_pair C)
find_package(Freetype 2.15.0 EXACT CONFIG REQUIRED PATHS "${FREETYPE_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
find_package(harfbuzz 15.2.0 EXACT CONFIG REQUIRED COMPONENTS vector raster subset PATHS "${FREETYPE_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
foreach(probe ft hb autohint)
  add_executable(${probe} "${probe}.c")
  target_include_directories(${probe} PRIVATE "${FREETYPE_ZLIB_ROOT}/include")
  target_link_libraries(${probe} PRIVATE Freetype::Freetype harfbuzz::vector harfbuzz::raster harfbuzz::subset)
  target_link_options(${probe} PRIVATE -Wl,-t)
  if(probe STREQUAL "autohint")
    target_link_options(${probe} PRIVATE -Wl,--wrap=hb_shape)
  endif()
endforeach()
CMAKE
cmake -G Ninja -S "$tmp/consumer" -B "$tmp/build" "${args[@]}" \
    "-DFREETYPE_PREFIX=$ft" "-DFREETYPE_FEATURE_PROFILE=rich-final" "-DFREETYPE_HARFBUZZ_ROOT=$hb" "-DFREETYPE_ZLIB_ROOT=$zlib" \
    "-DFREETYPE_BZIP2_ROOT=$bzip2" "-DFREETYPE_PNG_ROOT=$png" "-DFREETYPE_BROTLI_ROOT=$brotli"
for probe in ft hb autohint; do
    cmake --build "$tmp/build" --target "$probe" > "$tmp/$probe-cmake.trace" 2>&1 || { cat "$tmp/$probe-cmake.trace"; exit 1; }
    check_trace "$tmp/$probe-cmake.trace" "$probe"; check_binary "$tmp/build/$probe" "$probe"
done
echo "Paire FreeType/HarfBuzz finale $mode C/C++/CMake : PASS"
