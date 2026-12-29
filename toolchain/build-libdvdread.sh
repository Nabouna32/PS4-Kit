#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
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
printf '%s  %s\n' a0d47876548bec806774bbf8dbf20bb19ba139464383156b32eb8e59915b90a9 "$archive" | sha256sum -c -
mkdir -p "$out"
tar -xf "$archive" -C "$out"
source="$out/libdvdread-7.1.1"
prefix="$out/prefix"
printf '%s  %s\n' d6cb0e9e560f51085556949a84af12b79a00f10ab8b66c752537faf7cd665572 "$source/COPYING" | sha256sum -c -
patch --fuzz=0 -p1 -d "$source" < "$toolchain/libdvdread-7.1.1-no-css.patch"
args=()
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    export CC=clang-${llvm_major} CXX=clang++-${llvm_major}
    build_type=release
else
    export PS4_KIT_MODE="$mode"
    build_type="$mode"
    cat > "$out/cross.ini" <<EOF
[binaries]
c = '$sdk/bin/ps4-kit-cc'
ar = 'llvm-ar-${llvm_major}'
strip = 'llvm-strip-${llvm_major}'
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
    -Ddefault_library=static -Db_lto=false -Denable_docs=false -Dlibdvdcss=disabled
meson compile -C "$out/build" -j "${JOBS:-2}"
meson install -C "$out/build" --no-rebuild
test -s "$prefix/lib/libdvdread.a"
grep -Fx '#define DVDREAD_NO_CSS 1' "$out/build/config.h"
if grep -E '^#define (HAVE_DLFCN_H|HAVE_DVDCSS_DVDCSS_H|HAVE_DVDCSS_DVDCPXM_H) 1' "$out/build/config.h"; then exit 1; fi
llvm-nm-${llvm_major} --undefined-only "$prefix/lib/libdvdread.a" > "$out/undefined.txt"
if grep -Ei ' U (dlopen|dlsym|dlclose|dvdcss_|dvdcpxm_|getmntent|getmntent_r|getfsfile|setmntent)' "$out/undefined.txt"; then exit 1; fi
strings "$prefix/lib/libdvdread.a" > "$out/strings.txt"
if grep -E 'libdvdcss\.(so|dylib)|libdvdcss-2\.dll|dvdcss_open_stream|dvdcss_crack|Attempting to use device' "$out/strings.txt"; then exit 1; fi
printf 'Préfixe de travail libdvdread sans déchiffrement : %s\n' "$prefix"
"$toolchain/package-libdvdread.sh" "$mode" "$out"
