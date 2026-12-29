#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
{ [ "$#" = 5 ] || [ "$#" = 6 ]; } || { echo "Usage : $0 MODE SDK PREFIX LIBXML2 CREATE_FSELF [HOST_ZLIB_PREFIX]" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$3 xml=$4 fself=$5
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$prefix/share/libxslt-profile"
(cd "$prefix"; sha256sum --quiet -c share/libxslt-artifacts.sha256)
grep -Fx "$mode" "$xml/share/libxml2-profile"
(cd "$xml"; sha256sum --quiet -c share/libxml2-artifacts.sha256)
grep -Fx "$(sha256sum "$xml/share/libxml2-artifacts.sha256" | cut -d' ' -f1)  libxml2-artifacts.sha256" "$prefix/share/libxslt-libxml2.sha256"
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"
args=(-DCMAKE_TOOLCHAIN_FILE="$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}")
if [ "$mode" = host ]; then
    [ "$#" = 6 ] || exit 2
    zlib=$(realpath -e "$6")
else
    [ "$#" = 5 ] || exit 2
    zlib=$(realpath -e "$sdk")
fi
zliblib="$zlib/lib/libz.a"; zlibinc="$zlib/include"; zlibpc="$zlib/lib/pkgconfig"
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    cc=clang-${llvm_major}; cxx=clang++-${llvm_major}
    args=(-DCMAKE_C_COMPILER=clang-${llvm_major})
else
    case "$mode" in debug|release) ;; *) exit 2;; esac
    export PS4_KIT_MODE="$mode"
fi
bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib" | cmp - "$xml/share/libxml2-zlib.identity"
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$xml/lib/pkgconfig:$zlibpc"
export LIBXSLT_LIBXML2_ROOT="$xml"
pkg-config --exact-version=1.1.45 libxslt
pkg-config --exact-version=0.8.25 libexslt
pkg-config --exact-version=2.15.4 libxml-2.0
for pair in "libxslt:$prefix/lib/pkgconfig" "libexslt:$prefix/lib/pkgconfig" "libxml-2.0:$xml/lib/pkgconfig" "zlib:$zlibpc"; do
    name=${pair%%:*}; pcdir=${pair#*:}
    test "$(realpath "$(pkg-config --path "$name")")" = "$(realpath "$pcdir/$name.pc")"
done
test "$("$prefix/bin/xslt-config" --prefix)" = "$(realpath "$prefix")"
test "$("$prefix/bin/xslt-config" --version)" = 1.1.45
"$prefix/bin/xslt-config" --cflags --libs | grep -F 'libxml2'
export XSLT_PREFIX="$prefix"
. "$prefix/lib/xsltConf.sh"
test -n "$XSLT_LIBS"
read -r -a cflags <<< "$(pkg-config --static --cflags libexslt)"
read -r -a libs <<< "$(pkg-config --static --libs libexslt)"
for i in "${!libs[@]}"; do if [ "${libs[$i]}" = -lz ]; then libs[$i]="$zliblib"; fi; done
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
if [ "$mode" = host ]; then
    printf '%s\n' '<xsl:stylesheet version="1.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform"><xsl:template match="/"><ok/></xsl:template></xsl:stylesheet>' > "$tmp/style.xsl"
fi
check_trace() {
    local trace=$1 archive selected
    for archive in "$prefix/lib/libexslt.a" "$prefix/lib/libxslt.a" "$xml/lib/libxml2.a" "$zliblib"; do
        selected=$(grep -m1 -E "/$(basename "$archive")(\\(|$)" "$trace" | sed 's/(.*$//')
        test "$(realpath "$selected")" = "$(realpath "$archive")"
    done
}
check_binary() {
    local binary=$1
    if [ "$mode" = host ]; then
        timeout 10 "$binary" "$tmp/style.xsl"
    else
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$binary" -out="$binary.oelf" --eboot "$binary.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$binary.oelf" -P "$sdk/cmake/check-oelf.cmake"
        sha256sum "$binary.oelf"
    fi
}
for lang in c cpp; do
    driver=$cc; std=c11; xlang=c
    if [ "$lang" = cpp ]; then driver=$cxx; std=c++20; xlang=c++; fi
    "$driver" -std="$std" -Wall -Wextra -Werror -x "$xlang" "${cflags[@]}" -c "$toolchain/test-libxslt.c" -o "$tmp/$lang.o"
    "$driver" "$tmp/$lang.o" -Wl,-t "${libs[@]}" -o "$tmp/$lang" > "$tmp/$lang.trace" 2>&1 || { cat "$tmp/$lang.trace" >&2; exit 1; }
    check_trace "$tmp/$lang.trace"
    check_binary "$tmp/$lang"
done
mkdir "$tmp/consumer"
cp "$toolchain/test-libxslt.c" "$tmp/consumer/probe.c"
cat > "$tmp/consumer/CMakeLists.txt" <<'EOF'
cmake_minimum_required(VERSION 3.20)
project(xslt_consumer C)
find_package(LibXslt 1.1.45 EXACT CONFIG REQUIRED PATHS "${LIBXSLT_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe probe.c)
target_link_libraries(probe PRIVATE LibXslt::LibExslt)
target_link_options(probe PRIVATE -Wl,-t)
EOF
cmake -S "$tmp/consumer" -B "$tmp/build" -G Ninja "${args[@]}" "-DLIBXSLT_PREFIX=$prefix" \
    "-DLIBXSLT_LIBXML2_ROOT=$xml" "-DLIBXML2_ZLIB_LIBRARY=$zliblib" "-DLIBXML2_ZLIB_HEADER_DIR=$zlibinc"
cmake --build "$tmp/build" > "$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace" >&2; exit 1; }
check_trace "$tmp/cmake.trace"
check_binary "$tmp/build/probe"
echo "libxslt $mode : consommation ordinaire ; aucun test console"
