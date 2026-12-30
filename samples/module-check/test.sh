#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
cd "$(dirname "$0")"
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
for n in 1 2; do
  bash build.sh "$work/$n" probe.c libKitProbe ps4kit_module_probe
done
cmp "$work"/{1,2}/libKitProbe.prx
python3 -B - "$work/1/libKitProbe.oelf" <<'PY'
from check import check, nid
from pathlib import Path
import struct
import sys
data = Path(sys.argv[1]).read_bytes()
for needle in [nid("ps4kit_module_probe"), b"libkernel.prx",
               struct.pack("<QQQ", 24, 0x13C13F4BF, 0x1000051),
               struct.pack("<QQ", 0x61000031, 0)]:
    assert data.count(needle) == 1
    try:
        check(data.replace(needle, needle[:-1] + b"X"), ["ps4kit_module_probe"])
    except ValueError:
        continue
    raise AssertionError(needle)
PY
# Change only the TLS clause, with identical objects for each pair.
cd "$work/1"
sed '/^\s*\.tls : {/,/^\s*}/c\ .tls ALIGN(32) : ALIGN(32) { *(.tdata .tdata.*); *(.tbss .tbss.*); . = ALIGN(32); }' \
  module.x > padded.x
for mode in -pie -shared; do
  for script in module padded; do
    "$LLVM/ld.lld" -m elf_x86_64 "$mode" -e module_start --script "$script.x" \
      --eh-frame-hdr -L"$SDK/lib" -lkernel -o pair.elf crt.o module.o
    count=$(readelf -Wl pair.elf | grep -c GNU_RELRO)
    echo "$mode $script GNU_RELRO=$count"
    if [[ $script == padded ]]; then test "$count" = 2; else test "$count" = 1; fi
  done
done
