#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Limited to self-contained, freestanding C modules. Not an SDK driver mode.
set -euo pipefail
: "${SDK:?}" "${OPENORBIS:?}" "${LLVM:?LLVM bin directory}"
root=$(realpath "$(dirname "$0")/../..")
out=$(realpath -m "$1")
src=$(realpath "$2")
name=$3
shift 3
[[ "$name" =~ ^lib[A-Za-z0-9_]+$ && $# -gt 0 ]] || exit 2
"$LLVM/clang" --version | grep -F 'clang version 23.1.8'
"$LLVM/ld.lld" --version | grep -F 'LLD 23.1.8'
"$root/ps4-kit" info "$SDK" --json >/dev/null
(cd "$OPENORBIS" && sha256sum -c - <<'HASH'
f61b856cb9ec85c740e9b57acb3b5a39a1713aa61caee9444d9fb8c38e4e01bb  src/crt/crtlib.c
e52b4bf39ecf6db66c861d130fe89a67aec6e34c5af394faf60331a1655769c1  link.x
6232098c3eed1b801c97ae90f271315b898c11c5c630831abce7331b502f952c  bin/linux/create-fself
HASH
)
mkdir "$out"
cd "$out"
# Use linker bounds, not tentative one-element arrays in .bss.
sed 's/^void(\*__init_array/extern &/' "$OPENORBIS/src/crt/crtlib.c" > crtlib.c
sed 's/\*(\.init_array);/HIDDEN(__init_array_start = .); *(.init_array); HIDDEN(__init_array_end = .);/' \
  "$OPENORBIS/link.x" > module.x
cc=("$LLVM/clang" --target=x86_64-pc-freebsd12-elf -std=c11 -ffreestanding -fPIC
    -funwind-tables -fshort-wchar -O2 --sysroot="$SDK" -isystem "$SDK/include")
"${cc[@]}" -O0 -c crtlib.c -o crt.o
"${cc[@]}" -Wall -Wextra -Werror -fvisibility=hidden ${MODULE_INCLUDE:+-I"$MODULE_INCLUDE"} \
  -c "$src" -o module.o
LC_ALL=C readelf -WS module.o > object.txt
if grep -E "\.(tdata|tbss|init_array|fini_array|ctors|dtors)" object.txt; then
  echo "TLS and constructors are outside this module profile" >&2
  exit 1
fi
"$LLVM/ld.lld" -m elf_x86_64 -shared --no-undefined --script module.x --eh-frame-hdr \
  -L"$SDK/lib" -lkernel -o "$name.elf" crt.o module.o
python3 "$root/samples/libok-net-probe/tools/check_module_layout.py" "$name.elf"
# Reject initializers, TLS and relocations before conversion.
LC_ALL=C readelf -W -S -d -r "$name.elf" > elf.txt
if grep -E 'R_X86_64_|\.(tdata|tbss|fini_array|ctors|dtors)|\((INIT|FINI)_ARRAYSZ\) +[1-9]' elf.txt; then
  echo 'Unsupported runtime requirement' >&2
  exit 1
fi
OO_PS4_TOOLCHAIN="$SDK" "$OPENORBIS/bin/linux/create-fself" -in="$name.elf" \
  -out="$name.oelf" --lib="$name.prx" --paid 0x3800000000000011
python3 "$root/samples/libok-net-probe/tools/check_module_layout.py" --native "$name.oelf"
python3 "$root/toolchain/check-oelf-dynamic.py" "$name.oelf"
python3 "$root/samples/module-check/check.py" "$name.oelf" "$@"
sha256sum "$name.elf" "$name.oelf" "$name.prx"
