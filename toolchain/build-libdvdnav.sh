#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 5 ] || { echo "Usage : $0 MODE SDK ARCHIVE DVDREAD OUTPUT" >&2; exit 2; }
mode=$1 sdk=$2 archive=$3 dvdread=$4 out=$5
case "$mode" in host|debug|release) ;; *) exit 2;; esac
for path in "$sdk" "$archive" "$dvdread" "$out"; do
    [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || { echo "Chemin absolu sans espace requis" >&2; exit 2; }
done
test ! -e "$out"
toolchain=$(cd "$(dirname "$0")" && pwd)
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
test "$(meson --version)" = 1.10.1
grep -Fx "$mode" "$dvdread/share/dvdread-profile"
(cd "$dvdread"; sha256sum --quiet -c share/dvdread-artifacts.sha256)
test -s "$dvdread/share/libdvdread-7.1.1-no-css.patch"
export PKG_CONFIG_LIBDIR="$dvdread/lib/pkgconfig"
pkg-config --exact-version=7.1.1 dvdread
test "$(realpath "$(pkg-config --path dvdread)")" = "$(realpath "$dvdread/lib/pkgconfig/dvdread.pc")"
dvdread_symbols=$(llvm-nm-${llvm_major} --undefined-only "$dvdread/lib/libdvdread.a")
if grep -Ei ' U (dlopen|dlsym|dlclose|dvdcss_|dvdcpxm_)' <<< "$dvdread_symbols"; then
    echo "Fournisseur DVDread inattendu" >&2; exit 1
fi

printf '%s  %s\n' a2a18f5ad36d133c74bf9106b6445806fa253b09141a46392550394b647b221e "$archive" | sha256sum -c -
mkdir -p "$out"
tar -xf "$archive" -C "$out"
source="$out/libdvdnav-7.0.0"
prefix="$out/prefix"
printf '%s  %s\n' 32b1062f7da84967e7019d01ab805935caa7ab7321a7ced0e30ebe75e5df1670 "$source/COPYING" | sha256sum -c -
patch --fuzz=0 -p1 -d "$source" < "$toolchain/libdvdnav-7.0.0-stream-input.patch"
patch --fuzz=0 -p1 -d "$source" < "$toolchain/libdvdnav-7.0.0-filesystem.patch"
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
pkg-config = '/usr/bin/pkg-config'
[properties]
needs_exe_wrapper = true
pkg_config_libdir = ['$dvdread/lib/pkgconfig']
[host_machine]
system = 'freebsd'
cpu_family = 'x86_64'
cpu = 'x86_64'
endian = 'little'
EOF
    args+=(--cross-file "$out/cross.ini")
fi
meson setup "$out/build" "$source" --prefix "$prefix" --libdir lib --includedir include \
    "${args[@]}" --buildtype "$build_type" --wrap-mode=nofallback \
    -Ddefault_library=static -Db_lto=false -Denable_docs=false -Denable_examples=false
meson compile -C "$out/build" -j "${JOBS:-2}"
meson install -C "$out/build" --no-rebuild
test -s "$prefix/lib/libdvdnav.a"
llvm-nm-${llvm_major} --undefined-only "$prefix/lib/libdvdnav.a" > "$out/undefined.txt"
if grep -Ei ' U (dlopen|dlsym|dlclose|dvdcss_|dvdcpxm_)' "$out/undefined.txt"; then exit 1; fi
printf 'Préfixe de travail libdvdnav : %s\n' "$prefix"
"$toolchain/package-libdvdnav.sh" "$mode" "$dvdread" "$out"
