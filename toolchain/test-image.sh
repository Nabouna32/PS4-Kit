#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
cd "$(dirname "$0")/.."
sdk=$(realpath -e "$1")
archive=$(realpath -e "$2")
webp=()
if [[ -n "${3:-}" ]]; then
    webp=("-DWEBP_ARCHIVE=$(realpath -e "$3")")
fi
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT

configure() {
    cmake -G Ninja -S samples/image -B "$2" -DCMAKE_BUILD_TYPE="$3" \
        -DCMAKE_TOOLCHAIN_FILE="$sdk/cmake/ps4-kit.cmake" \
        -DSDL_IMAGE_ARCHIVE="$1" "${webp[@]}"
}

for mode in debug release; do
    if [[ "$mode" == debug ]]; then
        build_type=Debug
    else
        build_type=Release
    fi
    export PS4_KIT_MODE="$mode"
    build="$tmp/$mode"
    configure "$archive" "$build" "$build_type"
    cmake --build "$build" --parallel 6
    configure "$archive" "$build" "$build_type"
    ninja -C "$build" -n | grep 'no work to do' >/dev/null
    test -s "$build/licenses/SDL2_image.txt"
    llvm-nm-${llvm_major} --defined-only "$build/libps4kit_image.a" >"$tmp/symbols"
    grep -q ' T IMG_LoadPNG_RW$' "$tmp/symbols"
    if (( ${#webp[@]} )); then
        test -s "$build/licenses/webp/COPYING"
        test -s "$build/licenses/webp/PATENTS"
        llvm-nm-${llvm_major} --defined-only "$build/libps4kit_webp.a" >"$tmp/webp-symbols"
        grep -q ' T WebPDecodeRGBAInto$' "$tmp/webp-symbols"
        grep -q ' T WebPDemuxInternal$' "$tmp/webp-symbols"
    fi
    for language in c cpp; do
        OO_PS4_TOOLCHAIN="$sdk" create-fself -in="$build/probe-$language" \
            -out="$tmp/$mode-$language.oelf" \
            --eboot "$tmp/$mode-$language-eboot.bin" --paid 0x3800000000000055
        cmake -DOELF="$tmp/$mode-$language.oelf" -P "$sdk/cmake/check-oelf.cmake"
    done
done

mkdir -p "$tmp/old-sdk/include/SDL2" "$tmp/old-sdk/lib"
cat >"$tmp/old-sdk/include/SDL2/SDL_version.h" <<'EOF'
#define SDL_MAJOR_VERSION 2
#define SDL_MINOR_VERSION 0
#define SDL_PATCHLEVEL 8
EOF
touch "$tmp/old-sdk/lib/libSDL2.a"
if cmake -G Ninja -S samples/image -B "$tmp/old-sdk-build" \
    -DCMAKE_C_COMPILER=clang-${llvm_major} -DCMAKE_CXX_COMPILER=clang++-${llvm_major} \
    -DPS4_KIT_ROOT="$tmp/old-sdk" -DSDL_IMAGE_ARCHIVE="$archive" \
    >"$tmp/old-sdk-error" 2>&1; then
    echo "SDL2_image a accepté SDL 2.0.8, inférieur au minimum 2.0.9" >&2
    exit 1
fi
grep -q 'exige SDL >= 2.0.9' "$tmp/old-sdk-error"

touch "$tmp/bad"
if python3 -B toolchain/prepare-image.py "$tmp/bad" "$tmp/bad-output" \
    >"$tmp/archive-error" 2>&1; then
    echo "Archive SDL2_image altérée acceptée" >&2
    exit 1
fi
grep -q 'Empreinte SDL2_image incorrecte' "$tmp/archive-error"
if (( ${#webp[@]} )); then
    if python3 -B toolchain/prepare-webp.py "$tmp/bad" "$tmp/webp-bad" >"$tmp/error" 2>&1; then
        exit 1
    fi
    grep -q 'Empreinte WebP incorrecte' "$tmp/error"
fi
echo "SDL2_image 2.8.12 : C/C++20, Debug/Release, liaison, cache, notices, OELF, SDL minimal et refus vérifiés"
