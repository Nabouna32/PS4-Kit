#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-or-later
set -Eeuo pipefail
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
root=$(cd "$here/../.." && pwd -P)
sdk=${1:?SDK actif requis ou --host-only}
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
prefix="$tmp/prefix"
python3 -B "$here/package.py" "$prefix"
(cd "$prefix"; sha256sum -c --quiet share/avc-gpl-artifacts.sha256)
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
read -ra flags <<< "$(pkg-config --cflags ps4-kit-avc-gpl)"
args=(-std=c++20 -Wall -Wextra -Werror -UNDEBUG "${flags[@]}")
g++ "${args[@]}" -fsanitize=address,undefined -fno-sanitize-recover=all "$here/tests/test-avc-output.cpp" -o "$tmp/output"
"$tmp/output"
g++ "${args[@]}" -I"$root/runtime" -DSIMULATE_VD2 -fsanitize=address,undefined -fno-sanitize-recover=all "$here/tests/test-avc-decoder.cpp" -o "$tmp/decoder"
"$tmp/decoder"
if [[ "$sdk" == --host-only ]]; then
    echo "AVC GPL : simulations hôte, NV12, PTS et erreurs vérifiés"
    exit 0
fi
for header in videodec2.h avc_session.hpp; do
    cmp "$root/runtime/ps4-kit/$header" "$sdk/include/ps4-kit/$header"
done
export PS4_KIT_MODE=debug
"$sdk/bin/ps4-kit-c++" "${args[@]}" "$here/tests/test-avc-output.cpp" -o "$tmp/output.elf"
"$sdk/bin/ps4-kit-c++" "${args[@]}" -Wl,--no-gc-sections "$here/tests/test-avc-decoder.cpp" -lSceVideodec2 -lSceSysmodule -o "$tmp/decoder.elf"
llvm-readelf -Ws "$tmp/decoder.elf" > "$tmp/symbols"
for symbol in Decode Flush GetPictureInfo; do
    grep -Eq "UND +sceVideodec2${symbol}$" "$tmp/symbols"
done
echo "AVC GPL : simulations hôte, NV12, PTS, erreurs et lien Orbis vérifiés"
