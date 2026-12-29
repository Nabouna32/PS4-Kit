#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 2 ] || { echo "Usage : $0 PREFIX_HOST ARCHIVE_SQLITE_3_39_4" >&2; exit 2; }
prefix=$(realpath -e "$1")
archive=$(realpath -e "$2")
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx host "$prefix/share/sqlite-profile"
printf '%s  %s\n' cc1de214e69ef677cac3f6dd2000ccfcf4b672ab464a115d96f24707009a408630e762c3cda89741b728ab34c4d9f5b8f8b12e9b11448e8364642b4421c3393d "$archive" | sha512sum -c -
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
tar -xf "$archive" -C "$tmp"
source="$tmp/sqlite-autoconf-3390400"
clang-${llvm_major} -O1 -DSQLITE_OMIT_LOAD_EXTENSION -I"$source" "$source/sqlite3.c" "$toolchain/test-sqlite-migration.c" -pthread -lm -o "$tmp/old"
clang-${llvm_major} -O1 -I"$prefix/include" "$toolchain/test-sqlite-migration.c" "$prefix/lib/libsqlite3.a" -pthread -lm -o "$tmp/new"
"$tmp/old" create "$tmp/legacy.sqlite"
"$tmp/new" migrate "$tmp/legacy.sqlite"
"$tmp/old" verify "$tmp/legacy.sqlite"
