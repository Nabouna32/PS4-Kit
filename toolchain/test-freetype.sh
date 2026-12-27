#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
cd "$(dirname "$0")/.."
sdk=$(realpath -e "$1")
archive=$(realpath -e "$2")
font=$(realpath -e "$3")
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT

configure() {
    local directory="$1"
    shift
    cmake -G Ninja -S samples/freetype -B "$directory" -DFREETYPE_ARCHIVE="$archive" "$@"
}

for profile in Debug Release; do
    export PS4_KIT_MODE="${profile,,}"
    build="$tmp/$profile"
    options=(-DCMAKE_BUILD_TYPE="$profile" -DCMAKE_TOOLCHAIN_FILE="$sdk/cmake/ps4-kit.cmake")
    configure "$build" "${options[@]}"
    cmake --build "$build" --parallel 6
    configure "$build" "${options[@]}"
    ninja -C "$build" -n | grep 'no work to do' >/dev/null
    test -s "$build/licenses/freetype/docs/FTL.TXT"
    for language in c cpp; do
        OO_PS4_TOOLCHAIN="$sdk" create-fself -in="$build/probe-$language" \
            -out="$tmp/$profile-$language.oelf" \
            --eboot "$tmp/$profile-$language-eboot.bin" --paid 0x3800000000000055
        cmake -DOELF="$tmp/$profile-$language.oelf" -P "$sdk/cmake/check-oelf.cmake"
    done
done

unset PS4_KIT_MODE
configure "$tmp/host" -DCMAKE_BUILD_TYPE=Debug
cmake --build "$tmp/host" --parallel 6
printf 'invalid' > "$tmp/invalid"
for language in c cpp; do
    "$tmp/host/probe-$language" "$font"
    rc=0
    "$tmp/host/probe-$language" "$tmp/invalid" || rc=$?
    test "$rc" = 2
done

if python3 -B toolchain/prepare-freetype.py "$tmp/invalid" "$tmp/bad" >"$tmp/error" 2>&1; then
    exit 1
fi
grep -q 'Empreinte FreeType incorrecte' "$tmp/error"
touch "$tmp/host/PS4Kit/freetype-2.15.0/extra"
if configure "$tmp/host" >"$tmp/error" 2>&1; then
    exit 1
fi
grep -q 'Destination différente ou altérée' "$tmp/error"
echo "FreeType : rendu hôte, refus, notices, cache et quatre OELF vérifiés"
