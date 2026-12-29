#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
flags=$(pkg-config --cflags --libs libpng libjpeg freetype2)
read -ra args <<< "$flags"
"${HOST_CC:-clang-${llvm_major}}" -std=c11 -Wall -Wextra -Werror -O1 -fsanitize=address,undefined \
    -fno-sanitize-recover=all toolchain/test-images.c "${args[@]}" -o "$tmp/images"
timeout 10 "$tmp/images" "${1:-/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf}"
