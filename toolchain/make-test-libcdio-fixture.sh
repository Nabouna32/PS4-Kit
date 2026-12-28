#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
{ [ "$#" = 2 ] || [ "$#" = 3 ]; } || { echo "Usage : $0 GENISOIMAGE OUTPUT_NEUF [stat-copy]" >&2; exit 2; }
geniso=$(realpath -e "$1") out=$2
test -x "$geniso"
test ! -e "$out"
mkdir -p "$out/tree/NESTED"
printf 'PS4 Kit original ISO witness\n' >"$out/tree/NESTED/README.TXT"
printf 'Texte Unicode original\n' >"$out/tree/NESTED/Café.ordinaire.txt"
if [ "$#" = 3 ]; then
    test "$3" = stat-copy
    ln -s README.TXT "$out/tree/NESTED/LINK.TXT"
fi
LC_ALL=C.UTF-8 "$geniso" -quiet -R -J -udf -input-charset utf-8 -V KITISO -o "$out/kit.iso" "$out/tree"
sha256sum "$out/kit.iso" "$out/tree/NESTED/README.TXT" "$out/tree/NESTED/Café.ordinaire.txt"
