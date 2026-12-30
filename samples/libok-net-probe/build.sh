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
[[ "$d" == /* && ! -e "$d/normal" && ! -e "$d/privileged" ]] || {
    echo "Sortie occupée ou chemin relatif" >&2
    exit 1
}
export OO_PS4_TOOLCHAIN="$SDK"
AR_BIN=${AR_BIN:-llvm-ar}
NM_BIN=${NM_BIN:-llvm-nm}
CLANG_BIN=${CLANG_BIN:-clang-23}
LD_LLD_BIN=${LD_LLD_BIN:-ld.lld}
CREATE_FSELF="$OPENORBIS/bin/linux/create-fself"
mkdir -p "$d/objects" "$d/normal/stage/sce_sys" "$d/normal/stage/sce_module" "$d/normal/out" \
    "$d/privileged/stage/sce_sys" "$d/privileged/stage/sce_module" "$d/privileged/out"
libok_dir=samples/libok-net-probe/libok
"$SDK/bin/ps4-kit-cc" -std=gnu11 "$PS4_KIT_MODE_FLAG" -I"$libok_dir" \
    -c "$libok_dir/kernelrw.c" -o "$d/objects/kernelrw.o"
"$SDK/bin/ps4-kit-cc" -std=gnu11 "$PS4_KIT_MODE_FLAG" -I"$libok_dir" \
    -c "$libok_dir/sys_helper.c" -o "$d/objects/sys_helper.o"
"$SDK/bin/ps4-kit-cc" -std=gnu11 "$PS4_KIT_MODE_FLAG" -I"$libok_dir" \
    -c "$libok_dir/utils.c" -o "$d/objects/utils.o"
"$AR_BIN" rcs "$d/libok.a" "$d/objects/kernelrw.o" "$d/objects/sys_helper.o" "$d/objects/utils.o"
for symbol in sys_init_net_caps sys_get_ctx sys_mount_in_sandbox; do
    "$NM_BIN" --defined-only "$d/libok.a" | grep -Eq " [Tt] $symbol$"
done

module_dir=samples/libok-net-probe/module
"$CLANG_BIN" --target=x86_64-pc-freebsd12-elf -fPIC -ffreestanding -funwind-tables \
    -fno-stack-protector -c -isysroot "$OPENORBIS" -isystem "$OPENORBIS/include" \
    "$OPENORBIS/src/crt/crtlib.c" -o "$d/objects/crtlib.o"
"$CLANG_BIN" --target=x86_64-pc-freebsd12-elf -fPIC -ffreestanding -funwind-tables \
    -fno-stack-protector -c -isysroot "$OPENORBIS" -isystem "$OPENORBIS/include" \
    "$module_dir/probe.c" -o "$d/objects/module-probe.o"
"$LD_LLD_BIN" -m elf_x86_64 -shared --script "$OPENORBIS/link.x" --eh-frame-hdr \
    -L"$SDK/lib" -lkernel -o "$d/module.elf" "$d/objects/crtlib.o" "$d/objects/module-probe.o"
python3 samples/libok-net-probe/tools/check_module_layout.py "$d/module.elf"
for variant in normal privileged; do
    for module_name in App0 Data; do
        "$CREATE_FSELF" -in="$d/module.elf" -out="$d/$variant/module-$module_name.oelf" \
            --lib="$d/$variant/stage/sce_module/libKitProbe$module_name.prx" \
            --paid 0x3800000000000011
        python3 samples/libok-net-probe/tools/check_module_layout.py \
            --native "$d/$variant/module-$module_name.oelf"
    done
    elevate=0
    skip_modules=0
    title_id=KITN00618
    title="PS4 Kit - Probe normal"
    label=LIBOKNORM0000001
    if [[ "$variant" == privileged ]]; then
        elevate=1
        skip_modules=1
        title_id=KITP00618
        title="PS4 Kit - Probe prive"
        label=LIBOKPRIV0000001
    fi
    "$SDK/bin/ps4-kit-cc" -std=gnu11 -Wall -Wextra -Werror "$PS4_KIT_MODE_FLAG" \
        -DPROBE_ELEVATE="$elevate" -DPROBE_SKIP_MODULES="$skip_modules" \
        -Isamples/libok-net-probe/libok samples/libok-net-probe/main.c \
        "$d/libok.a" -o "$d/$variant/probe.elf"
    if readelf -dW "$d/$variant/probe.elf" | grep -Fq '[libok'; then
        echo "La bibliothèque libok doit être liée statiquement." >&2
        exit 1
    fi
    "$CREATE_FSELF" -in="$d/$variant/probe.elf" -out="$d/$variant/probe.oelf" \
        --eboot "$d/$variant/stage/eboot.bin" --paid 0x3800000000000055
    cp samples/kit-test/sce_sys/icon0.png "$d/$variant/stage/sce_sys/"
    GP4_FILES_MODE=1 NO_RIGHT_SPRX=1 bash scripts/make-pkg.sh \
        "$d/$variant/stage" "$title_id" "$title" 01.03 "$label" "$d/$variant/out"
done
