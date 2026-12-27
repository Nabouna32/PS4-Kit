#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
[ "$#" = 9 ] || { echo "Usage : $0 MODE LICENSE_PROFILE SDK ARCHIVE OPENSSL DAV1D BZIP2 XZ OUTPUT" >&2; exit 2; }
mode=$1 license=$2 sdk=$3 archive=$4 openssl=$5 dav1d=$6 bzip2=$7 xz=$8 out=$9
source="$out/ffmpeg-9.1"
prefix="$out/prefix"
toolchain=$(cd "$(dirname "$0")" && pwd)
if [ "$mode" = host ]; then
    zliblib=/usr/lib/x86_64-linux-gnu/libz.a; zlibinc=/usr/include
else
    zliblib="$sdk/lib/libz.a"; zlibinc="$sdk/include"
fi
for module in libavcodec libavformat libavfilter libavutil libswscale libswresample; do
    test -s "$prefix/lib/$module.a"
    pc="$prefix/lib/pkgconfig/$module.pc"
    sed -i -e 's|^prefix=.*$|prefix=${pcfiledir}/../..|' -e 's|^exec_prefix=.*$|exec_prefix=${prefix}|' \
        -e 's|^libdir=.*$|libdir=${prefix}/lib|' -e 's|^includedir=.*$|includedir=${prefix}/include|' "$pc"
done
mkdir -p "$prefix/share/licenses"
cp "$source"/COPYING* "$source/LICENSE.md" "$prefix/share/licenses/"
printf '%s\n' "$mode" > "$prefix/share/ffmpeg-profile"
printf '%s\n' "$license" > "$prefix/share/ffmpeg-license-profile"
for pair in "openssl:$openssl" "dav1d:$dav1d" "bzip2:$bzip2" "xz:$xz"; do
    name=${pair%%:*}; root=${pair#*:}
    printf '%s  %s\n' "$(sha256sum "$root/share/$name-artifacts.sha256" | cut -d' ' -f1)" "$name-artifacts.sha256"
done > "$prefix/share/ffmpeg-dependencies.sha256"
sha256sum "$zliblib" "$zlibinc/zlib.h" | sed -E 's|  .*/|  |' > "$prefix/share/ffmpeg-zlib.sha256"
cat > "$prefix/share/ffmpeg-source.sha256" <<'EOF'
# https://ffmpeg.org/releases/ffmpeg-9.1.tar.xz
# Signature GPG traditionnelle : FCF986EA15E6E293A5644F10B4322F04D67658D8.
1a4d394ae63d190a526cd052eb4415c156b5c5e2df37efab41a7de0b8fde2433  ffmpeg-9.1.tar.xz
EOF
cp "$toolchain/ffmpeg-9.1-fd-check.patch" "$prefix/share/"
cp "$source/ps4kit-fd.h" "$prefix/share/"
"$toolchain/finalize-ffmpeg.sh" "$out"
printf 'Préfixe autonome FFmpeg : %s\n' "$prefix"
