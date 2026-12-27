#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
[ "$#" = 2 ] || { echo "Usage : $0 SDK ARCHIVE_LIBFFI" >&2; exit 2; }
sdk=$(realpath -e "$1")
archive=$(realpath -e "$2")
toolchain=$(cd "$(dirname "$0")" && pwd)
fself=$(command -v create-fself)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
for mode in host debug release; do
    "$toolchain/build-libffi.sh" "$mode" "$sdk" "$archive" "$tmp/$mode"
    "$toolchain/test-libffi-package.sh" "$mode" "$sdk" "$tmp/$mode/prefix" "$fself"
done
