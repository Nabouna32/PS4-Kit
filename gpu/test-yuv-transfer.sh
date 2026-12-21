#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
"${HOST_CC:-clang-22}" -std=c11 -O2 -Wall -Wextra -Werror test-yuv-transfer.c -o "$tmp/probe" -lEGL -lGLESv2
timeout 45 "$tmp/probe"
