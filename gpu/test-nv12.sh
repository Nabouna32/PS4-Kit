#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
flags=(-Wall -Wextra -Werror -pedantic "-fsanitize=${HOST_SANITIZERS:-undefined}" -fno-sanitize-recover=all)
"${HOST_CC:-cc}" -std=c11 "${flags[@]}" "$root/test-nv12.c" -o "$tmp/c"
"$tmp/c"
"${HOST_CXX:-c++}" -std=c++17 -x c++ "${flags[@]}" "$root/test-nv12.c" -o "$tmp/cpp"
"$tmp/cpp"
