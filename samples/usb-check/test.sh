#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
cd "$(dirname "$0")/../.."
d=$(mktemp -d)
trap 'rm -rf -- "$d"' EXIT
"${HOST_CC:-clang-22}" -Wall -Wextra -Werror -I runtime -fsanitize=address,undefined \
    samples/usb-check/main.c -o "$d/check"
mkdir -p "$d/data" "$d/app0" "$d/mnt/usb0" "$d/mnt/usb7"
touch "$d/mnt/usb1"
"$d/check" "$d" > "$d/result"
grep 'slot=0 stat=0 distinct=0 open=0 close=0 capacity=0 changed=0' "$d/result"
grep 'slot=1 .*open=20 ' "$d/result"
grep 'slot=2 stat=2 ' "$d/result"
grep 'slot=7 .*open=0 close=0 capacity=0' "$d/result"
grep '^USB262 END$' "$d/result"
mv "$d/mnt" "$d/other"
"$d/check" "$d" > "$d/absent"
grep '^USB262 /data stat=0 ' "$d/absent"
grep '^USB262 /mnt stat=2 ' "$d/absent"
test "$(grep -c '^USB262 slot=.* stat=2 distinct=-1 ' "$d/absent")" = 8
grep '^USB262 END$' "$d/absent"
