#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 2 ] || { echo "Usage : $0 MODE BUILD_OUTPUT" >&2; exit 2; }
mode=$1 out=$(realpath -e "$2") prefix=$2/prefix
toolchain=$(cd "$(dirname "$0")" && pwd)
read -r version notice expected <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["version"],j["license_sha256"],j["opus_manifest_sha256"][sys.argv[2]])' "$toolchain/libopusenc.lock.json" "$mode")"
grep -Fx "$expected" "$out/opus.identity"
test -s "$prefix/lib/libopusenc.a"
llvm-ar-${llvm_major} t "$prefix/lib/libopusenc.a" >"$out/package-members.txt"
if grep -Ev '^[a-zA-Z0-9_]+[.]o$' "$out/package-members.txt"; then exit 1; fi
test "$(wc -l <"$out/package-members.txt")" = 6
printf '%s  %s\n' "$notice" "$prefix/share/doc/libopusenc/COPYING" | sha256sum -c -
mkdir -p "$prefix/share/licenses/libopusenc" "$prefix/lib/cmake/OpusEnc"
mv "$prefix/share/doc/libopusenc/COPYING" "$prefix/share/doc/libopusenc/AUTHORS" "$prefix/share/licenses/libopusenc/"
rm "$prefix/lib/libopusenc.la"
cp "$toolchain/libopusenc.lock.json" "$prefix/share/"
cp "$out/opus.identity" "$prefix/share/libopusenc-opus.identity"
printf '%s\n' "$mode" >"$prefix/share/libopusenc-profile"
sed -i -e 's|^prefix=.*$|prefix=${pcfiledir}/../..|' -e 's|^libdir=.*$|libdir=${prefix}/lib|' \
 -e 's|^Requires.private:.*|Requires.private: opus = 1.6.1|' -e 's|^Libs.private:.*|Libs.private: -lm|' \
 -e 's|^Cflags:.*|Cflags: -I${includedir} -I${includedir}/opus|' "$prefix/lib/pkgconfig/libopusenc.pc"
cp "$toolchain/OpusEncConfig.cmake" "$prefix/lib/cmake/OpusEnc/"
cat >"$out/opusenc-version.cmake" <<CMAKE
include(CMakePackageConfigHelpers)
write_basic_package_version_file("$prefix/lib/cmake/OpusEnc/OpusEncConfigVersion.cmake" VERSION $version COMPATIBILITY ExactVersion)
CMAKE
cmake -P "$out/opusenc-version.cmake"
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
if [ "$mode" != debug ]; then
 strings "$prefix/lib/libopusenc.a" >"$out/strings.txt"
 if grep -F "$out" "$out/strings.txt"; then echo "Chemin de build Opusenc" >&2; exit 1; fi
fi
llvm-nm-${llvm_major} --defined-only --extern-only "$prefix/lib/libopusenc.a" >"$out/defined.txt"
if grep -E '[[:space:]]opus_(encode|decode|encoder_create)$' "$out/defined.txt"; then echo "Codec Opus dupliqué" >&2; exit 1; fi
(
 cd "$prefix"
 test -z "$(find . -type l -print -quit)"
 test -z "$(find . -type f -name '*.so*' -print -quit)"
 find . -type f ! -path './share/libopusenc-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/libopusenc-artifacts.sha256
)
