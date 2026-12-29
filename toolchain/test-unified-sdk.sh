#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
export PSB="$tmp/port" SEED_SYSROOT="${1:?export PS4 Kit}"
unset PS4_SYSROOT CLANG_VER
bash scripts/seed-build-tree.sh
if PSB="$SEED_SYSROOT/nested" bash scripts/seed-build-tree.sh >"$tmp/error" 2>&1; then exit 1; fi
grep -q "Sortie imbriquée" "$tmp/error"
if bash scripts/seed-build-tree.sh >"$tmp/error" 2>&1; then exit 1; fi
grep -q 'déjà présent' "$tmp/error"
if [[ ${2:-} == --seed-only ]]; then
    echo "PS4 Kit : copie et refus du sysroot vérifiés"
    exit 0
fi
read -r llvm_version < "$PSB/sysroot/llvm-version.txt"
[[ "$llvm_version" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]
llvm_major="${llvm_version%%.*}"
if "$PSB/sysroot/bin/ps4-kit-cc" -shared -o "$tmp/empty.so" >"$tmp/error" 2>&1; then exit 1; fi
grep -q 'Unsupported link mode' "$tmp/error"
test ! -e "$tmp/empty.so"
for lang in c c++; do
    driver=ps4-kit-cc
    if [[ $lang == c++ ]]; then driver=ps4-kit-c++; fi
    "$PSB/sysroot/bin/$driver" -x "$lang" -c - -o "$tmp/$lang.o" <<'SRC'
#include <stddef.h>
#include <sys/stat.h>
#include <netinet/in.h>
typedef char layout[offsetof(struct stat, st_size) == 72 && sizeof(wchar_t) == 2 ? 1 : -1];
#if IP_MULTICAST_IF != 9 || IP_MULTICAST_TTL != 10 || IP_ADD_MEMBERSHIP != 12 || IP_DROP_MEMBERSHIP != 13
#error multicast
#endif
SRC
    llvm-readelf-${llvm_major} -h "$tmp/$lang.o" >"$tmp/header"
    grep -Eq "OS/ABI:.*FreeBSD" "$tmp/header"
done
echo "PS4 Kit : ports C et C++, fichiers, multicast et refus vérifiés"
