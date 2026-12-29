#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 4 ] || { echo "Usage : $0 MODE SDK ARCHIVE OUTPUT" >&2; exit 2; }
mode=$1 sdk=$2 archive=$(realpath -e "$3") out=$4
toolchain=$(cd "$(dirname "$0")" && pwd)
for path in "$sdk" "$archive" "$out"; do [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || exit 2; done
test ! -e "$out"
read -r version sha notice unicode <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["version"],j["sha256"],j["license_sha256"],j["unicode"])' "$toolchain/libunibreak.lock.json")"
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
mkdir "$out"
tar -xzf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/libunibreak-$version"
printf '%s  %s\n' "$notice" "$src/LICENCE" | sha256sum -c -
export LC_ALL=C AR=llvm-ar-${llvm_major} RANLIB=llvm-ranlib-${llvm_major} NM=llvm-nm-${llvm_major}
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
args=()
case "$mode" in
 host) unset PS4_KIT_MODE; export CC=clang-${llvm_major} CFLAGS='-O2';;
 debug|release) export PS4_KIT_MODE="$mode" CC="$sdk/bin/ps4-kit-cc" CFLAGS=""; args+=(--host=x86_64-pc-freebsd12);;
 *) exit 2;;
esac
mkdir "$out/build"
(
 cd "$out/build"
 "$src/configure" --build="$(gcc -dumpmachine)" "${args[@]}" --prefix="$out/prefix" --libdir="$out/prefix/lib" --disable-shared --enable-static
 make -j "${JOBS:-2}"
 if [ "$mode" = host ]; then make check; fi
 make install
)
prefix="$out/prefix"
test -s "$prefix/lib/libunibreak.a"
test "$(readlink "$prefix/lib/liblinebreak.a")" = libunibreak.a
# Alias historique non nécessaire : un seul fournisseur statique.
unlink "$prefix/lib/liblinebreak.a"
test -f "$prefix/lib/libunibreak.la"
unlink "$prefix/lib/libunibreak.la"
mkdir -p "$prefix/share/licenses/libunibreak" "$prefix/lib/cmake/unibreak"
cp "$src/LICENCE" "$prefix/share/licenses/libunibreak/"
cp "$toolchain/libunibreak.lock.json" "$prefix/share/"
cp "$toolchain/unibreak-config.cmake" "$toolchain/unibreak-config-version.cmake" "$prefix/lib/cmake/unibreak/"
printf '%s\n' "$mode" > "$prefix/share/libunibreak-profile"
(
 cd "$src/src"
 for table in linebreakdata linebreakauxdata wordbreakdata graphemebreakdata indicconjunctbreakdata eastasianwidthdata emojidata; do
    grep -Fl "$table.c" "$out/build/src/.deps/"*.Plo > /dev/null
 done
 for corpus in LineBreakTest WordBreakTest GraphemeBreakTest; do
    grep -Fx "# $corpus-$unicode.txt" "$corpus.txt" >&2
 done
 grep -F "# LineBreak-$unicode.txt" linebreakdata.c >&2
 grep -F "# WordBreakProperty-$unicode.txt" wordbreakdata.c >&2
 grep -F "# GraphemeBreakProperty-$unicode.txt" graphemebreakdata.c >&2
 sha256sum linebreakdata.c linebreakauxdata.c wordbreakdata.c graphemebreakdata.c indicconjunctbreakdata.c eastasianwidthdata.c emojidata.c *Break*Test.txt
) > "$prefix/share/libunibreak-unicode.sha256"
(
 cd "$src/src"
 for corpus in LineBreakTest WordBreakTest GraphemeBreakTest; do head -6 "$corpus.txt"; done
) > "$prefix/share/licenses/libunibreak/Unicode-notices.txt"
sed -i -e '/^libunibreak:$/d' -e 's|^prefix=.*$|prefix=${pcfiledir}/../..|' -e 's|^libdir=.*$|libdir=${prefix}/lib|' "$prefix/lib/pkgconfig/libunibreak.pc"
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
(
 cd "$prefix"
 test -z "$(find . -type l -print -quit)"
 test ! -d bin
 find . -type f ! -path './share/libunibreak-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/libunibreak-artifacts.sha256
)
