#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
here=$(cd -P -- "$(dirname -- "$0")" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
sdk="$tmp/sdk with spaces"
mkdir -p "$sdk/bin" "$tmp/tool"
touch "$sdk/sdk-manifest.json"
printf "%s\n" "$LLVM_VERSION" > "$sdk/llvm-version.txt"
printf '%s\n' '-Wl,--wrap=exit' '-Wl,--wrap=mmap' > "$sdk/link-wraps.txt"
for name in ps4-kit-cc ps4-kit-c++; do install -m 0755 "$here/orbis-sdk-cc" "$sdk/bin/$name"; done
for name in clang-${llvm_major} clang++-${llvm_major} ld.lld-${llvm_major}; do
  cat > "$tmp/tool/$name" <<'DRIVER'
#!/usr/bin/env bash
printf '%s\n' "${0##*/}" "$@"
DRIVER
  chmod +x "$tmp/tool/$name"
done
export PATH="$tmp/tool:$PATH"
"$sdk/bin/ps4-kit-cc" -c main.c -o main.o > "$tmp/compile"
grep -Fxq -- '--target=x86_64-pc-freebsd12-elf' "$tmp/compile"
grep -Fxq -- "-fshort-wchar" "$tmp/compile"
if grep -Fq -- "/lib/crt1.o" "$tmp/compile"; then exit 1; fi
"$sdk/bin/ps4-kit-c++" main.cpp -o main.elf > "$tmp/link"
grep -Fxq -- "clang++-${llvm_major}" "$tmp/link"
grep -Fxq -- "$sdk/include/c++/v1" "$tmp/link"
grep -Fxq -- "$sdk/lib/crt1.o" "$tmp/link"
grep -Fxq -- "--ld-path=$tmp/tool/ld.lld-${llvm_major}" "$tmp/link"
grep -Fxq -- '-Wl,--wrap=exit' "$tmp/link"
grep -Fxq -- '-Wl,--wrap=mmap' "$tmp/link"
grep -Fxq -- '-Wl,-m,elf_x86_64,--no-undefined,--no-dynamic-linker,--eh-frame-hdr' "$tmp/link"
# The caller controls the language of their inputs, not the SDK start objects.
"$sdk/bin/ps4-kit-c++" -x c++ source.raw -o explicit.elf > "$tmp/explicit"
awk -v crt="$sdk/lib/crt1.o" '
  prev == "-x" && $0 == "c++" { source = NR }
  $0 == "source.raw" { file = NR }
  prev == "-x" && $0 == "none" { reset = NR }
  $0 == crt { start = NR }
  { prev = $0 }
  END { if (!(source && source < file && file < reset && reset + 1 == start)) exit 1 }
' "$tmp/explicit"
"$sdk/bin/ps4-kit-cc" -c -x c source.raw -o explicit.o > "$tmp/explicit-compile"
grep -Fxq -- 'source.raw' "$tmp/explicit-compile"
if grep -Fxq -- 'none' "$tmp/explicit-compile"; then exit 1; fi
for invalid in -shared -r -fno-short-wchar --target=x86_64-linux-gnu; do
  if "$sdk/bin/ps4-kit-cc" "$invalid" main.c -o "$tmp/rejected" > "$tmp/stdout" 2> "$tmp/stderr"; then
    echo "Unexpected acceptance: $invalid" >&2; exit 1
  fi
  test ! -s "$tmp/stdout"
  test ! -e "$tmp/rejected"
done
mkdir -p "$sdk/cmake"
cp "$here/check-oelf.cmake" "$sdk/cmake/"
cat > "$tmp/tool/llvm-readelf-${llvm_major}" <<'READELF'
#!/usr/bin/env bash
printf '\n  LOAD 0x0 0x0 0x0 0x10 0x10 RW  0x1000\n'
READELF
chmod +x "$tmp/tool/llvm-readelf-${llvm_major}"
cmake -DOELF="$tmp/fixture.oelf" -P "$sdk/cmake/check-oelf.cmake"
printf 'Exported SDK compiler: target, linkage, path and rejected-mode fixtures passed.\n'
