#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/../toolchain/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
"${HOST_CC:-clang-${llvm_major}}" -std=c11 -O2 -Wall -Wextra -Werror test-yuv-transfer.c -o "$tmp/probe" -lEGL -lGLESv2
timeout 45 "$tmp/probe"
