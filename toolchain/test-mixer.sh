#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
cd "$(dirname "$0")/.."
sdk=$(realpath -e "$1")
archives=$(realpath -e "$2")
ports=$(realpath -m "$3")
archive=$(realpath -e "$4")
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
export PS4_KIT_MODE=debug
configure() {
    cmake -G Ninja -S samples/mixer -B "$tmp/build" -DCMAKE_BUILD_TYPE=Debug \
        -DCMAKE_TOOLCHAIN_FILE="$sdk/cmake/ps4-kit.cmake" -DXIPH_ARCHIVES="$archives" \
        -DXIPH_PORTS="$ports" -DSDL_MIXER_ARCHIVE="$1"
}
configure "$archive"
cmake --build "$tmp/build" --parallel 6
configure "$archive"
ninja -C "$tmp/build" -n | grep -q 'no work to do'
test -s "$tmp/build/licenses/SDL2_mixer.txt"
test -s "$tmp/build/licenses/minimp3.txt"
OO_PS4_TOOLCHAIN="$sdk" create-fself -in="$tmp/build/probe" -out="$tmp/probe.oelf" \
    --eboot "$tmp/eboot.bin" --paid 0x3800000000000055
cmake -DOELF="$tmp/probe.oelf" -P "$sdk/cmake/check-oelf.cmake"
touch "$tmp/bad"
if configure "$tmp/bad" >"$tmp/error" 2>&1; then exit 1; fi
grep -q 'Empreinte SDL2_mixer incorrecte' "$tmp/error"
echo "SDL2_mixer : liaison, cache, notices et refus vérifiés"
