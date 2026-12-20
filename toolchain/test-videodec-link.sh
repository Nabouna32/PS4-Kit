#!/usr/bin/env bash
# Offline link check only. No prototypes, module loading or firmware calls.
set -euo pipefail
archive=${1:?OpenOrbis archive required}
root=$(cd -- "$(dirname -- "$0")" && pwd)
expected=$(sed -n 's/^OPENORBIS_SHA256=//p' "$root/orbis-runtime.lock")
[[ $expected =~ ^[0-9a-f]{64}$ && $(sha256sum <"$archive") == "$expected  -" ]] ||
  { echo "Unexpected OpenOrbis archive" >&2; exit 1; }
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
tar -xOzf "$archive" OpenOrbis/PS4Toolchain/lib/libSceVideodec.so >"$tmp/libSceVideodec.so"
cd "$tmp"
symbols=(CreateDecoder Decode DeleteDecoder Flush MapMemory QueryResourceInfo Reset)
# Keep relocations in a data table. There is deliberately no executable entry.
echo '.section .data.rel.ro,"aw"' >imports.s
printf '.quad sceVideodec%s\n' "${symbols[@]}" >>imports.s
clang-22 --target=x86_64-pc-freebsd12-elf -c imports.s -o imports.o
link=(ld.lld-22 -m elf_x86_64 -shared --no-undefined imports.o)
if "${link[@]}" -o missing.so 2>missing.log; then
  echo "Unexpected link without Videodec" >&2
  exit 1
fi
grep -q 'undefined symbol: sceVideodecDecode' missing.log
"${link[@]}" -L. -lSceVideodec -o check.so
readelf -dW check.so | grep -F 'Shared library: [libSceVideodec.so]'
printf 'sceVideodec%s\n' "${symbols[@]}" | LC_ALL=C sort >expected
readelf --dyn-syms -W check.so | awk '$7=="UND" && $8!="" {print $8}' | LC_ALL=C sort >actual
diff -u expected actual
sha256sum libSceVideodec.so check.so
echo "Videodec imports PASS (7 symbols); no ABI or firmware validation"
