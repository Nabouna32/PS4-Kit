#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
cd "$(dirname "$0")/.."
if (( $# > 1 )); then echo 'Usage: check-runtime.sh [SDK]' >&2; exit 2; fi
for action in prepare inputs mesa export verify runtime; do ./ps4-kit "$action" --help >/dev/null; done
tmp="$(mktemp -d)"
trap 'rm -rf -- "$tmp"' EXIT
python3 -B toolchain/test-thread-dtors.py --host-cc "${HOST_CC:-clang-22}"
"${HOST_CXX:-clang++-22}" -std=c++20 -Wall -Wextra -Werror \
    runtime/ps4_statvfs.cpp toolchain/test-statvfs.cpp -o "$tmp/statvfs"
mkfifo "$tmp/statvfs-fifo"
timeout 10 "$tmp/statvfs" "$tmp/statvfs-fifo"
echo "PASS statvfs (dont tube nommé sans écrivain)"
if (( $# )); then
    python3 -B toolchain/test-compiler-selection.py
    python3 -B toolchain/test-orbis-abi.py "$1"
    bash toolchain/test-unified-sdk.sh "$1"
    python3 -B toolchain/test-local-runtime.py --sdk "$1"
    bash toolchain/test-llvm22-app.sh "$1"
    bash toolchain/test-app-modes.sh "$1"
fi
