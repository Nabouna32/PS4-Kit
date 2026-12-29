#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
{ [ "$#" = 7 ] || [ "$#" = 12 ]; } || { echo "Usage : $0 MODE SDK ARCHIVE MESON_SCRIPT FREETYPE EXPAT OUTPUT [HB ZLIB BZIP2 PNG BROTLI]" >&2; exit 2; }
mode=$1 sdk=$2 archive=$3 meson=$4 freetype=$5 expat=$6 out=$7
shift 7
case "$mode" in host|debug|release) ;; *) exit 2;; esac
for path in "$sdk" "$archive" "$meson" "$freetype" "$expat" "$out"; do
    [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || { echo "Chemin absolu sans espace requis" >&2; exit 2; }
done
test ! -e "$out"
toolchain=$(cd "$(dirname "$0")" && pwd)
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
test "$(python3 "$meson" --version)" = 1.12.1
source "$toolchain/fontconfig-closure.sh"
fontconfig_closure "$mode" "$freetype" "$expat" "$@"
export PKG_CONFIG_LIBDIR="$fc_pc_path"
if [ "$fc_feature" = rich-final ] && [ "$mode" != host ]; then test "$(realpath "$fc_zlib")" = "$(realpath "$sdk")"; fi
pkg-config --exact-version=26.7.20 freetype2
test "$(pkg-config --variable=freetype_release freetype2)" = 2.15.0
pkg-config --exact-version=2.11.0 expat
for pair in "freetype2:$freetype" "expat:$expat"; do
    name=${pair%%:*}; root=${pair#*:}
    test "$(realpath "$(pkg-config --path "$name")")" = "$(realpath "$root/lib/pkgconfig/$name.pc")"
done
printf '%s  %s\n' 658937378798af476cac8afe4a2e9ca85c34c5e4279d2f06187be59f67d011ba "$archive" | sha256sum -c -
mkdir -p "$out"
tar -xf "$archive" -C "$out"
source="$out/fontconfig-a4e25ec391d417e4bca052fbfa5cd7ce5f7fd39e"
prefix="$out/prefix"
printf '%s  %s\n' 51a51aa9823704fd90bccc616cdd17ebabb5b2b3e9cbde886ca02c7002288067 "$source/COPYING" | sha256sum -c -
patch --fuzz=0 -p1 -d "$source" < "$toolchain/fontconfig-2.18.2-explicit-config.patch"
patch --fuzz=0 -p1 -d "$source" < "$toolchain/fontconfig-2.18.2-gperf-data.patch"
args=()
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    export CC=clang-${llvm_major} CXX=clang++-${llvm_major}
    build_type=release
else
    export PS4_KIT_MODE="$mode"
    build_type="$mode"
    pc_list=$(python3 -B -c 'import sys; print(repr(sys.argv[1:]))' "${fc_pkg_dirs[@]}")
    cat > "$out/cross.ini" <<EOF
[binaries]
c = '$sdk/bin/ps4-kit-cc'
ar = 'llvm-ar-${llvm_major}'
strip = 'llvm-strip-${llvm_major}'
pkg-config = '/usr/bin/pkg-config'
[properties]
needs_exe_wrapper = true
pkg_config_libdir = $pc_list
[host_machine]
system = 'freebsd'
cpu_family = 'x86_64'
cpu = 'x86_64'
endian = 'little'
EOF
    args+=(--cross-file "$out/cross.ini")
fi
python3 "$meson" setup "$out/build" "$source" --prefix "$prefix" --libdir lib --includedir include \
    "${args[@]}" --buildtype "$build_type" --wrap-mode=nofallback \
    -Ddefault_library=static -Dprefer_static=true -Db_lto=false -Ddoc=disabled -Dnls=disabled -Dtests=disabled \
    -Dtests-external-fonts=disabled -Dtools=disabled -Dcache-build=disabled -Dfontations=disabled \
    '-Ddefault-fonts-dirs=[]' '-Dadditional-fonts-dirs=[]' -Dxml-backend=expat -Diconv=enabled
python3 "$meson" compile -C "$out/build" -j "${JOBS:-2}"
python3 "$meson" install -C "$out/build" --no-rebuild
test -s "$prefix/lib/libfontconfig.a"
printf 'Préfixe de travail Fontconfig : %s\n' "$prefix"
