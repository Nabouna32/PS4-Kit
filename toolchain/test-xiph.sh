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
flags=()
while read -r name path; do
    case "$name" in ogg|vorbis|opus|opusfile|flac)
        flags+=("-I$path/include" "-L$path/lib")
        if [[ $name == opus ]]; then flags+=("-I$path/include/opus"); fi ;;
    esac
done <"$tmp/list"
"$sdk/bin/ps4-kit-cc" "${flags[@]}" samples/xiph/main.c -lFLAC -lvorbisfile -lvorbisenc -lvorbis \
    -lopusfile -lopus -logg -o "$tmp/probe.elf"
OO_PS4_TOOLCHAIN="$sdk" create-fself -in="$tmp/probe.elf" -out="$tmp/probe.oelf" \
    --eboot "$tmp/eboot.bin" --paid 0x3800000000000055
cmake -DOELF="$tmp/probe.oelf" -P "$sdk/cmake/check-oelf.cmake"
mkdir "$tmp/cache"
ogg=$(awk '$1=="ogg" {print $2}' "$tmp/list")
cp -a "$(dirname "$ogg")" "$tmp/cache/"
printf x >>"$tmp"/cache/ogg-*/port/lib/libogg.a
if prepare "$tmp/cache" >"$tmp/log" 2>&1; then exit 1; fi
grep -q 'Composant altéré' "$tmp/log"
if prepare "$sdk/ports-test" >"$tmp/log" 2>&1; then exit 1; fi
grep -q 'distinct du SDK' "$tmp/log"
echo 'Cache, liaison et refus vérifiés'
