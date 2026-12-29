#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" -le 1 ] || { echo "Usage : $0 [SDK]" >&2; exit 2; }
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
for lang in c cpp; do
    compiler="${HOST_CC:-clang-${llvm_major}}"; std=c11; xlang=c
    if [ "$lang" = cpp ]; then compiler="${HOST_CXX:-clang++-${llvm_major}}"; std=c++20; xlang=c++; fi
    "$compiler" -std="$std" -D_GNU_SOURCE -Wall -Wextra -Werror -Iruntime -x "$xlang" \
      -fsanitize=address,undefined -fno-sanitize-recover=all toolchain/test-cpython-fd-policy.c -o "$tmp/$lang"
    "$tmp/$lang"
done
if [ "$#" = 0 ]; then exit 0; fi
sdk=$(realpath -e "$1")
for mode in debug release; do
    for lang in c cpp; do
        driver="$sdk/bin/ps4-kit-cc"; std=c11; xlang=c
        if [ "$lang" = cpp ]; then driver="$sdk/bin/ps4-kit-c++"; std=c++20; xlang=c++; fi
        name="$tmp/$mode-$lang"
        PS4_KIT_MODE="$mode" "$driver" -std="$std" -Wall -Wextra -Werror -Iruntime -x "$xlang" -c toolchain/test-cpython-fd-policy.c -o "$name.o"
        PS4_KIT_MODE="$mode" "$driver" "$name.o" -lSceNet -o "$name"
    done
done
echo "CPython FD policy : liaison Orbis C/C++ Debug/Release, aucune exécution console"
