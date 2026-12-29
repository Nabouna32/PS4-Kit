#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" -le 3 ] || { echo "Usage : $0 [SDK [CREATE_FSELF [OUTPUT]]]" >&2; exit 2; }
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
printf probe > "$tmp/fixture"
for lang in c cpp; do
    compiler="${HOST_CC:-clang-${llvm_major}}"; std=c11; xlang=c
    if [ "$lang" = cpp ]; then compiler="${HOST_CXX:-clang++-${llvm_major}}"; std=c++20; xlang=c++; fi
    "$compiler" -std="$std" -D_GNU_SOURCE -Wall -Wextra -Werror -Iruntime -x "$xlang" \
      -fsanitize=address,undefined -fno-sanitize-recover=all toolchain/test-fd-contract.c -o "$tmp/$lang"
    timeout 10 "$tmp/$lang" "$tmp/fixture"
done
if [ "$#" = 0 ]; then exit 0; fi
sdk=$(realpath -e "$1")
out="$tmp"
if [ "$#" = 3 ]; then
    out=$3
    [[ "$out" == /* && ! -e "$out" ]] || { echo "Sortie absolue neuve requise" >&2; exit 2; }
    mkdir "$out"
fi
for mode in debug release; do
    for lang in c cpp; do
        driver="$sdk/bin/ps4-kit-cc"; std=c11; xlang=c
        if [ "$lang" = cpp ]; then driver="$sdk/bin/ps4-kit-c++"; std=c++20; xlang=c++; fi
        name="$out/fd-$mode-$lang"
        PS4_KIT_MODE="$mode" "$driver" -std="$std" -Wall -Wextra -Werror -Iruntime -x "$xlang" -c toolchain/test-fd-contract.c -o "$name.o"
        PS4_KIT_MODE="$mode" "$driver" "$name.o" -lSceNet -o "$name"
        if [ "$#" -ge 2 ]; then
            OO_PS4_TOOLCHAIN="$sdk" "$2" -in="$name" -out="$name.oelf" --eboot "$name.eboot" --paid 0x3800000000000055 >/dev/null
            cmake -DOELF="$name.oelf" -P "$sdk/cmake/check-oelf.cmake"
            sha256sum "$name.oelf"
        fi
    done
done
echo "FD contrat : liaison Orbis C/C++ Debug/Release, aucune exécution console"
