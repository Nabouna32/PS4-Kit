#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
cd "$(dirname "$0")/../.."
d=${1:?répertoire de sortie absolu}
: "${SDK:?export LLVM 22}" "${OPENORBIS:?OpenOrbis 0.5.4}"
log_options=()
case "${PS4_KIT_MODE:?utiliser ./ps4-kit build}" in
    debug) id=KITD00197 ;;
    release) id=KITR00197; log_options=(samples/videodec2-check/release-log.c -Wl,--wrap=sceKernelDebugOutText) ;;
    qualification) id=KITQ00197 ;;
    *) exit 2 ;;
esac
[[ "$PS4_KIT_MODE_FLAG" == "-DPS4_KIT_${PS4_KIT_MODE^^}=1" ]] || exit 2
export OO_PS4_TOOLCHAIN="$OPENORBIS"
lib="$OPENORBIS/lib/libSceVideodec2.so"
echo "ce337199daa267e6595514ed0732abd403c07f56043f6696d9ad078939c324da  $lib" | sha256sum -c -
[[ "$d" == /* && ! -e "$d/stage" && ! -e "$d/out" ]] || { echo "Sortie occupée ou relative" >&2; exit 1; }
mkdir -p "$d/stage/sce_sys" "$d/out"
bash samples/videodec2-check/generate.sh "$d"
"$SDK/bin/ps4-kit-cc" -I"$d" -O2 -DVIDEO_ONLY "$PS4_KIT_MODE_FLAG" "-DBUILD_ID=\"VD2A13-$PS4_KIT_MODE\"" -Wall -Wextra -Werror \
    samples/videodec2-check/main.c "${log_options[@]}" -lSceSysmodule -L"$OPENORBIS/lib" -lSceVideodec2 -o "$d/probe.elf"
readelf -dW "$d/probe.elf" | grep -F '[libSceVideodec2.so]'
if [[ $PS4_KIT_MODE == release ]]; then
    nm -u "$d/probe.elf" > "$d/imports.txt"
    if grep -Fwq sceKernelDebugOutText "$d/imports.txt"; then
        echo "Import klog inattendu en release" >&2
        exit 1
    fi
fi
create-fself -in="$d/probe.elf" -out="$d/probe.oelf" --eboot "$d/stage/eboot.bin" --paid 0x3800000000000055
cp samples/kit-test/sce_sys/icon0.png "$d/stage/sce_sys/"
GP4_FILES_MODE=1 NO_RIGHT_SPRX=1 bash scripts/make-pkg.sh "$d/stage" "$id" "PS4 Kit - VD2 A13 $PS4_KIT_MODE" 01.00 VD2PROBE00000013 "$d/out"
