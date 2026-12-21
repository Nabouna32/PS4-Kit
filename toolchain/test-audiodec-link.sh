#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
cd "$(dirname "$0")/.."
sdk=$(realpath -e "${1:?export PS4 Kit}")
archive=$(realpath -e "${2:?archive OpenOrbis}")
expected=$(sed -n 's/^OPENORBIS_SHA256=//p' toolchain/orbis-runtime.lock)
[[ $expected =~ ^[0-9a-f]{64}$ && $(sha256sum <"$archive") == "$expected  -" ]] ||
    { echo "Archive non conforme" >&2; exit 1; }
python3 -B toolchain/verify-orbis-sdk.py --output "$sdk"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cd "$tmp"
tar xOzf "$archive" OpenOrbis/PS4Toolchain/lib/libSceAudiodec.so >libSceAudiodec.so
echo "5e2d8710dd3413130d272187ffc479943969d2696ffff9209d4ca0cc496c9d54  libSceAudiodec.so" | sha256sum -c -
cat >imports.c <<'SRC'
#include <orbis/Audiodec.h>
int32_t (*volatile init)(uint32_t) = sceAudiodecInitLibrary;
int32_t (*volatile create)(OrbisAudiodecCtrl *, uint32_t) = sceAudiodecCreateDecoder;
int32_t (*volatile decode)(int32_t, OrbisAudiodecCtrl *) = sceAudiodecDecode;
int32_t (*volatile clear)(int32_t) = sceAudiodecClearContext;
int32_t (*volatile destroy)(int32_t) = sceAudiodecDeleteDecoder;
int32_t (*volatile term)(uint32_t) = sceAudiodecTermLibrary;
int main(void) { return 0; }
SRC
for mode in debug release; do
    for driver in ps4-kit-cc ps4-kit-c++; do
        export PS4_KIT_MODE=$mode
        lang=c
        if [[ $driver == ps4-kit-c++ ]]; then lang=c++; fi
        cc="$sdk/bin/$driver"
        "$cc" -x "$lang" -Werror -c imports.c -o imports.o
        if "$cc" imports.o -o missing.elf 2>error; then exit 1; fi
        grep -Fq 'undefined symbol: sceAudiodecDecode' error
        "$cc" imports.o -L. -lSceAudiodec -o imports.elf
        readelf -dW imports.elf | grep -F '[libSceAudiodec.so]'
        test "$(nm -u imports.elf | grep -c sceAudiodec)" = 6
    done
done
echo "PASS Audiodec, liaison isolée uniquement"
