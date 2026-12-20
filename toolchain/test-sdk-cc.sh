#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
here=$(cd -P -- "$(dirname -- "$0")" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
sdk="$tmp/sdk with spaces"
mkdir -p "$sdk/bin" "$tmp/tool"
touch "$sdk/sdk-manifest.json"
printf '%s\n' '-Wl,--wrap=exit' '-Wl,--wrap=mmap' > "$sdk/link-wraps.txt"
for name in ps4-kit-cc ps4-kit-c++; do install -m 0755 "$here/orbis-sdk-cc" "$sdk/bin/$name"; done
for name in clang-22 clang++-22 ld.lld-22; do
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
grep -Fxq -- 'clang++-22' "$tmp/link"
grep -Fxq -- "$sdk/include/c++/v1" "$tmp/link"
grep -Fxq -- "$sdk/lib/crt1.o" "$tmp/link"
grep -Fxq -- "--ld-path=$tmp/tool/ld.lld-22" "$tmp/link"
grep -Fxq -- '-Wl,--wrap=exit' "$tmp/link"
grep -Fxq -- '-Wl,--wrap=mmap' "$tmp/link"
grep -Fxq -- '-Wl,-m,elf_x86_64,--no-undefined,--no-dynamic-linker,--eh-frame-hdr' "$tmp/link"
for invalid in -shared -r -fno-short-wchar --target=x86_64-linux-gnu; do
  if "$sdk/bin/ps4-kit-cc" "$invalid" main.c -o "$tmp/rejected" > "$tmp/stdout" 2> "$tmp/stderr"; then
    echo "Unexpected acceptance: $invalid" >&2; exit 1
  fi
  test ! -s "$tmp/stdout"
  test ! -e "$tmp/rejected"
done
printf 'Exported SDK compiler: target, linkage, path and rejected-mode fixtures passed.\n'
