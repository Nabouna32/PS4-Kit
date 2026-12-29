#!/usr/bin/env bash
# Offline link check only. No prototypes, module loading or firmware calls.
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
usage() { echo "Usage: $0 OPENORBIS_ARCHIVE [--videodec2]" >&2; exit 2; }
(( $# >= 1 && $# <= 2 )) || usage
archive=$1
case "${2:-}" in
  "")
    module=Videodec
    symbols=(CreateDecoder Decode DeleteDecoder Flush MapMemory QueryResourceInfo Reset)
    ;;
  --videodec2)
    module=Videodec2
    symbols=(QueryComputeMemoryInfo AllocateComputeQueue QueryDecoderMemoryInfo CreateDecoder Decode
             GetPictureInfo GetAvcPictureInfo Flush Reset DeleteDecoder ReleaseComputeQueue)
    ;;
  *) usage ;;
esac
root=$(cd -- "$(dirname -- "$0")" && pwd)
expected=$(sed -n 's/^OPENORBIS_SHA256=//p' "$root/orbis-runtime.lock")
[[ $expected =~ ^[0-9a-f]{64}$ && $(sha256sum <"$archive") == "$expected  -" ]] ||
  { echo "Unexpected OpenOrbis archive" >&2; exit 1; }
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
library="libSce$module.so"
tar -xOzf "$archive" "OpenOrbis/PS4Toolchain/lib/$library" >"$tmp/$library"
cd "$tmp"
# Keep relocations in a data table. There is deliberately no executable entry.
echo '.section .data.rel.ro,"aw"' >imports.s
printf ".quad sce${module}%s\n" "${symbols[@]}" >>imports.s
clang-${llvm_major} --target=x86_64-pc-freebsd12-elf -c imports.s -o imports.o
link=(ld.lld-${llvm_major} -m elf_x86_64 -shared --no-undefined imports.o)
if "${link[@]}" -o missing.so 2>missing.log; then
  echo "Unexpected link without $module" >&2
  exit 1
fi
grep -Fq "undefined symbol: sce${module}Decode" missing.log
"${link[@]}" -L. "-lSce$module" -o check.so
needed=$(readelf -dW check.so | sed -n 's/.*Shared library: \[\(.*\)\]/\1/p')
[[ $needed == "$library" ]]
printf "sce${module}%s\n" "${symbols[@]}" | LC_ALL=C sort >expected
readelf --dyn-syms -W check.so | awk '$7=="UND" && $8!="" {print $8}' | LC_ALL=C sort >actual
diff -u expected actual
sha256sum "$library" check.so
echo "$module imports PASS (${#symbols[@]} symbols); no ABI or firmware validation"
