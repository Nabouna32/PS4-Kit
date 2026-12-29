#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
cd "$(dirname "$0")/../.."
d=${1:?répertoire absolu neuf}
[[ $d = /* && ! -e $d ]] || exit 2
export OO_PS4_TOOLCHAIN="${SDK:?export PS4 Kit qualifié}"
mkdir -p "$d/stage/sce_sys" "$d/out"
PS4_KIT_MODE=debug "$SDK/bin/ps4-kit-cc" -Wall -Wextra -Werror samples/usb-check/main.c \
    -lps4kit-volumes -lSceSysmodule -lSceUsbStorageAux -lSceUsbStorage -o "$d/probe.elf"
create-fself -in="$d/probe.elf" -out="$d/probe.oelf" --eboot "$d/stage/eboot.bin" --paid 0x3800000000000055
# Contrôler les imports après conversion, avant toute création de paquet.
LC_ALL=C strings "$d/probe.oelf" > "$d/imports.txt"
grep -Fxq libSceUsbStorage.prx "$d/imports.txt"
grep -Fxq libSceUsbStorageAux "$d/imports.txt"
pair=
for nid in 2LrlpFmBTC8 OeJdPEmLYX4 w1mZOJCxvhQ; do
    entry=$(grep -E "^$nid#[A-Za-z0-9+-]+#[A-Za-z0-9+-]+$" "$d/imports.txt")
    [[ $entry != *$'\n'* ]]
    current=${entry#*#}
    [[ -z $pair || $pair == "$current" ]]
    pair=$current
done
cp samples/kit-test/sce_sys/icon0.png "$d/stage/sce_sys/"
GP4_FILES_MODE=1 NO_RIGHT_SPRX=1 bash scripts/make-pkg.sh "$d/stage" KITD00260 \
    "PS4 Kit - USB V13" 01.12 USBPROBE00000260 "$d/out"
