#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 2 ] || { echo "Usage : $0 MODE BUILD_OUTPUT" >&2; exit 2; }
mode=$1 out=$(realpath -e "$2") prefix=$2/prefix
toolchain=$(cd "$(dirname "$0")" && pwd)
case "$mode" in host|debug|release) ;; *) exit 2;; esac
test -s "$prefix/lib/libfstrcmp.a"
# L'archive libtool contient seulement les 17 unités de traduction amont.
expected=$'string.o\ndowncase.o\nfmemcmp.o\nfmemcmpi.o\nfstrcasecmp.o\nfstrcasecmpi.o\nfstrcmp.o\nfstrcmpi.o\nfstrcoll.o\nfstrcolli.o\nfwcscmp.o\nfwcscmpi.o\nmbs_to_wcs.o\nnmalloc.o\nprogram_name.o\nversion.o\nversion_print.o'
test "$(llvm-ar-${llvm_major} t "$prefix/lib/libfstrcmp.a")" = "$expected"
mkdir -p "$prefix/share/licenses/fstrcmp" "$prefix/lib/cmake/fstrcmp"
cp "$out/fstrcmp-0.7.D001/LICENSE" "$prefix/share/licenses/fstrcmp/"
cp "$toolchain/fstrcmp.lock.json" "$toolchain"/fstrcmp-0.7.D001-*.patch "$prefix/share/"
cp "$toolchain/fstrcmp-config.cmake" "$toolchain/fstrcmp-config-version.cmake" "$prefix/lib/cmake/fstrcmp/"
printf '%s\n' "$mode" >"$prefix/share/fstrcmp-profile"
printf '%s\n' 'fstrcmp 0.7.D001 static PIC, per-call comparison workspace, locale conversion depends on libc; GPL-3.0-or-later distribution, individual source notices preserved.' >"$prefix/share/fstrcmp-build-contract"
# Ne pas exporter une métadonnée libtool liée au chemin de construction.
test -f "$prefix/lib/libfstrcmp.la"
rm "$prefix/lib/libfstrcmp.la"
pc="$prefix/lib/pkgconfig/fstrcmp.pc"
sed -i 's|^prefix=.*$|prefix=${pcfiledir}/../..|;s|^exec_prefix=.*$|exec_prefix=${prefix}|;s|^bindir=.*$|bindir=${prefix}/bin|;s|^includedir=.*$|includedir=${prefix}/include|;s|^libdir=.*$|libdir=${prefix}/lib|;s|^mandir=.*$|mandir=${prefix}/share/man|;s|^datarootdir=.*$|datarootdir=${prefix}/share|' "$pc"
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
(cd "$prefix"; test -z "$(find . -type l -print -quit)"
 test -z "$(find . -name '*.so*' -print -quit)"
 test ! -d bin && test ! -d libexec
 find . -type f ! -path './share/fstrcmp-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/fstrcmp-artifacts.sha256)
