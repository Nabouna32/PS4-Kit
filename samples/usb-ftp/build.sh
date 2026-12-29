#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
cd "$(dirname "$0")/../.."
d=${1:?répertoire absolu neuf}
[[ $d = /* && ! -e $d ]] || exit 2
export OO_PS4_TOOLCHAIN="${SDK:?export PS4 Kit qualifié}"
./ps4-kit verify --output "$SDK"
mkdir -p "$d/stage/sce_sys" "$d/out"
PS4_KIT_MODE=debug "$SDK/bin/ps4-kit-cc" -Wall -Wextra -Werror samples/usb-ftp/main.c -lSceNet -o "$d/probe.elf"
create-fself -in="$d/probe.elf" -out="$d/probe.oelf" --eboot "$d/stage/eboot.bin" --paid 0x3800000000000055
cmake -DOELF="$d/probe.oelf" -P "$SDK/cmake/check-oelf.cmake"
cp samples/kit-test/sce_sys/icon0.png "$d/stage/sce_sys/"
GP4_FILES_MODE=1 NO_RIGHT_SPRX=1 bash scripts/make-pkg.sh "$d/stage" KITD00260 \
    "PS4 Kit - USB V14" 01.13 USBPROBE00000260 "$d/out"
