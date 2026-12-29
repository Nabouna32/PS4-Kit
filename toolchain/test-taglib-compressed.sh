#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 5 ] || { echo "Usage : $0 MODE SDK PREFIX ZLIB CREATE_FSELF" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$(realpath -e "$3") zlib=$(realpath -e "$4") fself=$5
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$prefix/share/taglib-profile"
(cd "$prefix"; sha256sum --quiet -c share/taglib-artifacts.sha256)
bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib" | cmp - "$prefix/share/taglib-zlib.identity"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
case "$mode" in
 host) unset PS4_KIT_MODE; cxx=clang++-${llvm_major};;
 debug|release) export PS4_KIT_MODE="$mode"; cxx="$sdk/bin/ps4-kit-c++";;
 *) exit 2;;
esac
"$cxx" -std=c++17 -Wall -Wextra -Werror -I"$prefix/include" -I"$zlib/include" "$toolchain/test-taglib-compressed.cpp" "$prefix/lib/libtag.a" "$zlib/lib/libz.a" -Wl,-t -o "$tmp/probe" > "$tmp/trace" 2>&1 || { cat "$tmp/trace"; exit 1; }
for archive in "$prefix/lib/libtag.a" "$zlib/lib/libz.a"; do
    selected=$(grep -m1 -E "/${archive##*/}(\\(|$)" "$tmp/trace" | sed 's/(.*$//')
    test "$(realpath "$selected")" = "$archive"
done
if [ "$mode" = host ]; then "$tmp/probe"
else
    OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$tmp/probe" -out="$tmp/probe.oelf" --eboot "$tmp/probe.eboot" --paid 0x3800000000000055 >/dev/null
    cmake -DOELF="$tmp/probe.oelf" -P "$sdk/cmake/check-oelf.cmake"
fi
