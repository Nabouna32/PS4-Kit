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
mkdir -p "$d/objects" "$d/stage/sce_sys" "$d/out"
libok_dir=samples/libok-net-probe/libok
"$SDK/bin/ps4-kit-cc" -std=gnu11 "$PS4_KIT_MODE_FLAG" -I"$libok_dir" \
    -c "$libok_dir/kernelrw.c" -o "$d/objects/kernelrw.o"
"$SDK/bin/ps4-kit-cc" -std=gnu11 "$PS4_KIT_MODE_FLAG" -I"$libok_dir" \
    -c "$libok_dir/sys_helper.c" -o "$d/objects/sys_helper.o"
"$SDK/bin/ps4-kit-cc" -std=gnu11 "$PS4_KIT_MODE_FLAG" -I"$libok_dir" \
    -c "$libok_dir/utils.c" -o "$d/objects/utils.o"
AR_BIN=${AR_BIN:-llvm-ar}
"$AR_BIN" rcs "$d/libok.a" "$d/objects/kernelrw.o" "$d/objects/sys_helper.o" "$d/objects/utils.o"
for symbol in sys_init_net_caps sys_get_ctx sys_mount_in_sandbox; do
    llvm-nm --defined-only "$d/libok.a" | grep -Eq " [Tt] $symbol$"
done
"$SDK/bin/ps4-kit-cc" -std=gnu11 -Wall -Wextra -Werror "$PS4_KIT_MODE_FLAG" \
    -Isamples/libok-net-probe/libok samples/libok-net-probe/main.c "$d/libok.a" \
    -o "$d/probe.elf"
if readelf -dW "$d/probe.elf" | grep -Fq '[libok'; then
    echo "La bibliothèque libok doit être liée statiquement." >&2
    exit 1
fi
create-fself -in="$d/probe.elf" -out="$d/probe.oelf" --eboot "$d/stage/eboot.bin" --paid 0x3800000000000055
cp samples/kit-test/sce_sys/icon0.png "$d/stage/sce_sys/"
GP4_FILES_MODE=1 NO_RIGHT_SPRX=1 bash scripts/make-pkg.sh "$d/stage" \
    KITD00615 "PS4 Kit - libok multicast probe" 01.01 LIBOKPROBE000001 "$d/out"
