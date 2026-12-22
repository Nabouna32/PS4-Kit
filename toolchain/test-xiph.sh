#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
cd "$(dirname "$0")/.."
sdk=$(realpath -e "$1")
archives=$(realpath -e "$2")
out=$(realpath -m "$3")
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
export PS4_KIT_MODE=debug
prepare() { ./ps4-kit port xiph --sdk "$sdk" --archives "$archives" --output "$1"; }
prepare "$out"
prepare "$out" >"$tmp/list"
[[ $(grep -c '^Cache vérifié' "$tmp/list") == 5 ]]
configure() {
    cmake -G Ninja -S samples/xiph -B "$tmp/build" -DCMAKE_BUILD_TYPE=Debug \
        -DCMAKE_TOOLCHAIN_FILE="$sdk/cmake/ps4-kit.cmake" \
        -DXIPH_ARCHIVES="$archives" -DXIPH_PORTS="$1"
}
configure "$out"
cmake --build "$tmp/build"
configure "$out"
ninja -C "$tmp/build" -n | grep -q 'no work to do'
OO_PS4_TOOLCHAIN="$sdk" create-fself -in="$tmp/build/probe" -out="$tmp/probe.oelf" \
    --eboot "$tmp/eboot.bin" --paid 0x3800000000000055
cmake -DOELF="$tmp/probe.oelf" -P "$sdk/cmake/check-oelf.cmake"
mkdir "$tmp/cache"
ogg=$(awk '$1=="ogg" {print $2}' "$tmp/list")
cp -a "$(dirname "$ogg")" "$tmp/cache/"
printf x >>"$tmp"/cache/ogg-*/port/lib/libogg.a
if configure "$tmp/cache" >"$tmp/log" 2>&1; then exit 1; fi
grep -q 'Composant altéré' "$tmp/log"
if prepare "$sdk/ports-test" >"$tmp/log" 2>&1; then exit 1; fi
grep -q 'distinct du SDK' "$tmp/log"
if cmake -G Ninja -S samples/xiph -B "$tmp/host" -DCMAKE_BUILD_TYPE=Debug >"$tmp/host.log" 2>&1; then exit 1; fi
grep -q "Xiph exige le SDK" "$tmp/host.log"
echo 'Cache, liaison et refus vérifiés'
