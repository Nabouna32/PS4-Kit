#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
[ "$#" = 3 ] || { echo "Usage : $0 ARCHIVE PREFIX_HOST ZLIB_HOST" >&2; exit 2; }
toolchain=$(cd "$(dirname "$0")" && pwd)
source "$toolchain/orbis-runtime.lock"
archive=$(realpath -e "$1")
host=$(realpath -e "$2")
zlib=$(realpath -e "$3")
sha=$(python3 -B -c 'import json,sys; print(json.load(open(sys.argv[1]))["sha256"])' "$toolchain/taglib.lock.json")
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
grep -Fx host "$host/share/taglib-profile"
(cd "$host"; sha256sum --quiet -c share/taglib-artifacts.sha256)
bash "$toolchain/check-zlib-provider.sh" host "$zlib" | cmp - "$host/share/taglib-zlib.identity"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
mkdir -p "$tmp/taglib/toolkit" "$tmp/shim/ps4-kit"
tar -xOzf "$archive" taglib-2.3.2/taglib/toolkit/tdebuglistener.cpp > "$tmp/taglib/toolkit/tdebuglistener.cpp"
patch --batch --forward --fuzz=0 -p1 -d "$tmp" < "$toolchain/taglib-orbis-diagnostics.patch"
cat > "$tmp/shim/ps4-kit/diagnostics.h" <<'H'
#pragma once
#ifdef TEST_RELEASE
#define PS4_KIT_DEBUG_ONLY(...) do {} while (0)
#define PS4_KIT_TRACE(text) ((void)0)
#else
extern "C" void test_taglib_trace(const char *);
#define PS4_KIT_DEBUG_ONLY(...) do { __VA_ARGS__; } while (0)
#define PS4_KIT_TRACE(text) test_taglib_trace(text)
#endif
H
for mode in debug release; do
    flags=()
    if [ "$mode" = release ]; then flags=(-DTEST_RELEASE); fi
    clang++-${LLVM_VERSION%%.*} -std=c++17 -Wall -Wextra -Werror -D__ORBIS__ -DTAGLIB_STATIC "${flags[@]}" \
      "-I$tmp/shim" "-I$host/include/taglib" "$tmp/taglib/toolkit/tdebuglistener.cpp" \
      "$toolchain/test-taglib-debug-listener.cpp" "$host/lib/libtag.a" "$zlib/lib/libz.a" -o "$tmp/$mode"
    "$tmp/$mode"
    echo "TagLib listener Orbis simulé $mode : PASS"
done
