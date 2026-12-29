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
nasm -v | grep -F 'NASM version 3.01'
printf '%s  %s\n' ca96b1d0ba3f01f55de7231d775892b64994ba061aaeeaaa4f662a390b3abf9e "$archive" | sha256sum -c -
mkdir -p "$out"
tar -xf "$archive" -C "$out"
source="$out/dav1d-1.5.5"
prefix="$out/prefix"
printf '%s  %s\n' dd92c3c2247c5651606fc23a5e2d6a1ebc5ace9a3e49cbde0e12f05ad1cb1ee5 "$source/COPYING" | sha256sum -c -
args=()
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    export CC=clang-${llvm_major} CXX=clang++-${llvm_major}
    build_type=release
else
    # Le triplet FreeBSD ne change pas le typedef cpu_set_t de la libc Kit.
    patch --fuzz=0 -p1 -d "$source" < "$toolchain/dav1d-1.5.5-orbis-affinity.patch"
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
    -Ddefault_library=static -Db_lto=false -Dbitdepths=8,16 -Denable_asm=true -Dtrim_dsp=false \
    -Denable_tools=false -Denable_examples=false -Denable_tests=false -Denable_docs=false -Dxxhash_muxer=disabled
meson compile -C "$out/build" -j "${JOBS:-2}"
meson install -C "$out/build" --no-rebuild
test -s "$prefix/lib/libdav1d.a"
test -s "$prefix/include/dav1d/dav1d.h"
grep -Fx '#define HAVE_ASM 1' "$out/build/config.h"
test -z "$(find "$prefix/lib" -type f -name '*.so*' -print -quit)"
llvm-nm-${llvm_major} --defined-only "$prefix/lib/libdav1d.a" > "$out/defined.txt"
for symbol in dav1d_open dav1d_send_data dav1d_get_picture dav1d_set_cpu_flags_mask dav1d_get_cpu_flags_x86; do
    grep -E " T $symbol$" "$out/defined.txt"
done
pc="$prefix/lib/pkgconfig/dav1d.pc"
# Meson installe le .pc sous libdata sur FreeBSD. Le contrat Kit est lib/pkgconfig.
if [ -f "$prefix/libdata/pkgconfig/dav1d.pc" ]; then
    test ! -e "$pc"
    mkdir -p "$prefix/lib/pkgconfig"
    mv "$prefix/libdata/pkgconfig/dav1d.pc" "$pc"
    rmdir "$prefix/libdata/pkgconfig" "$prefix/libdata"
fi
sed -i -e 's|^prefix=.*$|prefix=${pcfiledir}/../..|' -e 's|^exec_prefix=.*$|exec_prefix=${prefix}|' \
    -e 's|^libdir=.*$|libdir=${prefix}/lib|' -e 's|^includedir=.*$|includedir=${prefix}/include|' "$pc"
mkdir -p "$prefix/share/licenses" "$prefix/lib/cmake/dav1d"
cp "$source/COPYING" "$prefix/share/licenses/dav1d-COPYING"
if [ "$mode" != host ]; then cp "$toolchain/dav1d-1.5.5-orbis-affinity.patch" "$prefix/share/"; fi
cp "$toolchain/dav1dConfig.cmake" "$toolchain/dav1dConfigVersion.cmake" "$prefix/lib/cmake/dav1d/"
printf '%s\n' "$mode" > "$prefix/share/dav1d-profile"
printf '%s\n' 'Meson 1.10.1' 'NASM 3.01' '8/16 bitdepth, ASM runtime dispatch, trim_dsp=false' > "$prefix/share/dav1d-build-contract"
cat > "$prefix/share/dav1d-source.sha256" <<'EOF'
# https://download.videolan.org/videolan/dav1d/1.5.5/dav1d-1.5.5.tar.xz
# Signature détachée : 65F7C6B4206BD057A7EB73787180713BE58D1ADC (clé VideoLAN publiée).
ca96b1d0ba3f01f55de7231d775892b64994ba061aaeeaaa4f662a390b3abf9e  dav1d-1.5.5.tar.xz
EOF
(
    cd "$prefix"
    test -z "$(find . -type l -print -quit)"
    find . -type f ! -path './share/dav1d-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/dav1d-artifacts.sha256
)
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
pkg-config --exact-version=1.5.5 dav1d
pkg-config --static --cflags --libs dav1d
printf 'Préfixe autonome dav1d : %s\n' "$prefix"
