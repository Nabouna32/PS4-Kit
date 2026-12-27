#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
[ "$#" = 4 ] || { echo "Usage : $0 MODE SDK ARCHIVE OUTPUT" >&2; exit 2; }
mode=$1 sdk=$2 archive=$3 out=$4
case "$mode" in host|debug|release) ;; *) exit 2;; esac
for path in "$sdk" "$archive" "$out"; do
    [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || { echo "Chemin absolu sans espace requis" >&2; exit 2; }
done
test ! -e "$out"
toolchain=$(cd "$(dirname "$0")" && pwd)
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
test "$(meson --version)" = 1.10.1
printf '%s  %s\n' bb477cbd4cfbfc7787d9d05b71ee5e70430f5cfebf1297497f7e83547958050f "$archive" | sha256sum -c -
printf '%s  %s\n' e3ed8dc7fab472ad382b1b6cd068f1dc0084c34e5ec2c460c1dd84fa14a9d368c4d7af08a23efc5057e7f021f5812222c01247d5f304632716c94fc8c689a1a2 "$archive" | sha512sum -c -
mkdir -p "$out"
tar -xf "$archive" -C "$out"
source="$out/libudfread-1.2.0"
prefix="$out/prefix"
printf '%s  %s\n' dc626520dcd53a22f727af3ee42c770e56c97a64fe3adb063799d8ab032fe551 "$source/COPYING" | sha256sum -c -
args=()
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    export CC=clang-22 CXX=clang++-22
    build_type=release
else
    export PS4_KIT_MODE="$mode"
    build_type="$mode"
    cat > "$out/cross.ini" <<EOF
[binaries]
c = '$sdk/bin/ps4-kit-cc'
ar = 'llvm-ar-22'
strip = 'llvm-strip-22'
pkg-config = '$sdk/bin/ps4-kit-pkg-config'
[properties]
needs_exe_wrapper = true
[host_machine]
system = 'freebsd'
cpu_family = 'x86_64'
cpu = 'x86_64'
endian = 'little'
EOF
    args+=(--cross-file "$out/cross.ini")
fi
meson setup "$out/build" "$source" --prefix "$prefix" --libdir lib --includedir include \
    "${args[@]}" --buildtype "$build_type" --wrap-mode=nodownload \
    -Ddefault_library=static -Db_lto=false -Denable_examples=false -Dembed_udfread=false
meson compile -C "$out/build" -j "${JOBS:-2}"
meson install -C "$out/build" --no-rebuild
test -s "$prefix/lib/libudfread.a"
for h in udfread.h blockinput.h udfread-version.h; do test -s "$prefix/include/udfread/$h"; done
grep -Fx '#define HAVE_PTHREAD_H 1' "$out/build/config.h"
test -z "$(find "$prefix/lib" -type f -name '*.so*' -print -quit)"
llvm-nm-22 --defined-only "$prefix/lib/libudfread.a" > "$out/defined.txt"
for symbol in udfread_init udfread_open udfread_open_input udfread_close udfread_file_read udfread_file_seek udfread_read_blocks; do
    grep -E " T $symbol$" "$out/defined.txt"
done
pc="$prefix/lib/pkgconfig/libudfread.pc"
if [ -f "$prefix/libdata/pkgconfig/libudfread.pc" ]; then
    test ! -e "$pc"
    mkdir -p "$prefix/lib/pkgconfig"
    mv "$prefix/libdata/pkgconfig/libudfread.pc" "$pc"
    rmdir "$prefix/libdata/pkgconfig" "$prefix/libdata"
fi
sed -i -e 's|^prefix=.*$|prefix=${pcfiledir}/../..|' -e 's|^exec_prefix=.*$|exec_prefix=${prefix}|' \
    -e 's|^libdir=.*$|libdir=${prefix}/lib|' -e 's|^includedir=.*$|includedir=${prefix}/include|' "$pc"
# Métadonnées CMake et qualification à compléter sur les archives réelles.
mkdir -p "$prefix/share/licenses"
cp "$source/COPYING" "$prefix/share/licenses/libudfread-COPYING"
printf '%s\n' "$mode" > "$prefix/share/libudfread-profile"
cat > "$prefix/share/libudfread-source.sha256" <<'EOF'
# https://download.videolan.org/pub/videolan/libudfread/1.2.0/libudfread-1.2.0.tar.xz
# SHA-512 publiée vérifiée, aucune signature publiée constatée.
bb477cbd4cfbfc7787d9d05b71ee5e70430f5cfebf1297497f7e83547958050f  libudfread-1.2.0.tar.xz
EOF
printf 'Préfixe de travail libudfread : %s\n' "$prefix"
