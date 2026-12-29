#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 5 ] || { echo "Usage : $0 MODE SDK PREFIX ZLIB CREATE_FSELF" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$(realpath -e "$3") zlib=$(realpath -e "$4") fself=$5
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$prefix/share/libdeflate-profile"
(cd "$prefix"; sha256sum --quiet -c share/libdeflate-artifacts.sha256)
case "$mode" in
 host)
  unset PS4_KIT_MODE; cc=clang-${llvm_major}
  test "$(sha256sum "$zlib/share/zlib-artifacts.sha256" | cut -d' ' -f1)" = 12b4f40f8f69d10a7918c72d42a4e028ecb4332d43d3ad20eb9c6033052b482b
  (cd "$zlib"; sha256sum --quiet -c share/zlib-artifacts.sha256);;
 debug|release)
  export PS4_KIT_MODE="$mode"; cc="$sdk/bin/ps4-kit-cc"
  test "$zlib" = "$(realpath -e "$sdk")"
  test "$(sha256sum "$sdk/sdk-manifest.json" | cut -d' ' -f1)" = b2f48b4a4f3d4b1f959f5aca2445924d5a06b8fe0ce699a944384095112b52c1;;
 *) exit 2;;
esac
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
"$cc" -std=c17 -Wall -Wextra -Werror -I"$prefix/include" -I"$zlib/include" "$toolchain/test-libdeflate-zlib.c" -Wl,-t "$prefix/lib/libdeflate.a" "$zlib/lib/libz.a" -o "$tmp/probe" >"$tmp/trace" 2>&1 || { cat "$tmp/trace"; exit 1; }
for a in "$prefix/lib/libdeflate.a" "$zlib/lib/libz.a"; do
 selected=$(grep -m1 -F "$(basename "$a")" "$tmp/trace" | sed 's/(.*$//')
 test "$(realpath "$selected")" = "$a"
done
if [ "$mode" = host ]; then "$tmp/probe"
else
 OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$tmp/probe" -out="$tmp/probe.oelf" --eboot "$tmp/probe.eboot" --paid 0x3800000000000055 >/dev/null
 cmake -DOELF="$tmp/probe.oelf" -P "$sdk/cmake/check-oelf.cmake"
 python3 -B "$toolchain/check-oelf-dynamic.py" "$tmp/probe.oelf"
fi
