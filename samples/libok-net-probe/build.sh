#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
cd "$(dirname "$0")/../.."
d=${1:?répertoire de sortie absolu neuf}
: "${SDK:?export PS4 Kit qualifié}" "${OPENORBIS:?OpenOrbis 0.5.4 requis}"
[[ "${PS4_KIT_MODE:?utiliser ./ps4-kit build debug}" == debug ]] || {
    echo "La sonde doit être construite en mode debug pour conserver les journaux." >&2
    exit 2
}
[[ "${PS4_KIT_MODE_FLAG:-}" == "-DPS4_KIT_DEBUG=1" ]] || exit 2
export OO_PS4_TOOLCHAIN="$SDK"
[[ "$d" == /* && ! -e "$d/stage" && ! -e "$d/out" ]] || {
    echo "Sortie occupée ou chemin relatif" >&2
    exit 1
}
mkdir -p "$d/stage/sce_sys" "$d/out"
"$SDK/bin/ps4-kit-cc" -std=gnu11 -Wall -Wextra -Werror -Wno-unused-parameter \
    "$PS4_KIT_MODE_FLAG" -I samples/libok-net-probe/libok \
    samples/libok-net-probe/main.c \
    samples/libok-net-probe/libok/kernelrw.c \
    samples/libok-net-probe/libok/sys_helper.c \
    samples/libok-net-probe/libok/utils.c \
    -o "$d/probe.elf"
create-fself -in="$d/probe.elf" -out="$d/probe.oelf" --eboot "$d/stage/eboot.bin" --paid 0x3800000000000055
cp samples/kit-test/sce_sys/icon0.png "$d/stage/sce_sys/"
GP4_FILES_MODE=1 NO_RIGHT_SPRX=1 bash scripts/make-pkg.sh "$d/stage" \
    KITD00615 "PS4 Kit - libok multicast probe" 01.00 LIBOKPROBE000001 "$d/out"
