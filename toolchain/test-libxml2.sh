#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
{ [ "$#" = 4 ] || [ "$#" = 5 ]; } || { echo "Usage : $0 MODE SDK PREFIX CREATE_FSELF [HOST_ZLIB_PREFIX]" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$3 fself=$4
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$prefix/share/libxml2-profile"
(cd "$prefix"; sha256sum --quiet -c share/libxml2-artifacts.sha256)
# Ne pas confondre chemins de débogage avec chemins runtime de catalogue.
if llvm-strings-${llvm_major} "$prefix/lib/libxml2.a" | grep -E 'file://[^ ]*/(xml|sgml)/catalog|/etc/(xml|sgml)/catalog'; then
    echo "Catalogue implicite détecté" >&2; exit 1
fi
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"
args=(-DCMAKE_TOOLCHAIN_FILE="$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}")
if [ "$mode" = host ]; then
    [ "$#" = 5 ] || exit 2
    zlib=$(realpath -e "$5")
else
    [ "$#" = 4 ] || exit 2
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
bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib" | cmp - "$prefix/share/libxml2-zlib.identity"
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$zlibpc"
pkg-config --exact-version=2.15.4 libxml-2.0
test "$(realpath "$(pkg-config --path libxml-2.0)")" = "$(realpath "$prefix/lib/pkgconfig/libxml-2.0.pc")"
test "$(realpath "$(pkg-config --path zlib)")" = "$(realpath "$zlibpc/zlib.pc")"
test "$("$prefix/bin/xml2-config" --prefix)" = "$(realpath "$prefix")"
test "$("$prefix/bin/xml2-config" --version)" = 2.15.4
"$prefix/bin/xml2-config" --cflags | grep -F "$prefix/include/libxml2"
read -r -a cflags <<< "$(pkg-config --static --cflags libxml-2.0)"
read -r -a libs <<< "$(pkg-config --static --libs libxml-2.0)"
for i in "${!libs[@]}"; do if [ "${libs[i]}" = -lz ]; then libs[i]="$zliblib"; fi; done
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
if [ "$mode" = host ]; then
    printf '%s\n' '<catalog xmlns="urn:oasis:names:tc:entity:xmlns:xml:catalog"><uri name="urn:ps4kit:catalog-test" uri="urn:ps4kit:synthetic-result"/></catalog>' > "$tmp/catalog.xml"
    python3 - "$tmp/synthetic.xml.gz" <<'PY'
import gzip, pathlib, sys
pathlib.Path(sys.argv[1]).write_bytes(gzip.compress("<root><item id='1'>éclair</item><item id='2'>café</item></root>".encode(), mtime=0))
PY
fi
check_trace() {
    local trace=$1 archive selected
    for archive in "$prefix/lib/libxml2.a" "$zliblib"; do
        selected=$(grep -m1 -E "/$(basename "$archive")(\\(|$)" "$trace" | sed 's/(.*$//')
        test "$(realpath "$selected")" = "$(realpath "$archive")"
    done
}
check_binary() {
    local binary=$1
    if [ "$mode" = host ]; then
        timeout 10 "$binary" "$tmp/synthetic.xml.gz" "$tmp/catalog.xml"
    else
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$binary" -out="$binary.oelf" --eboot "$binary.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$binary.oelf" -P "$sdk/cmake/check-oelf.cmake"
        sha256sum "$binary.oelf"
    fi
}
for lang in c cpp; do
    driver=$cc; std=c11; xlang=c
    if [ "$lang" = cpp ]; then driver=$cxx; std=c++20; xlang=c++; fi
    "$driver" -std="$std" -Wall -Wextra -Werror -x "$xlang" "${cflags[@]}" -c "$toolchain/test-libxml2.c" -o "$tmp/$lang.o"
    "$driver" "$tmp/$lang.o" -Wl,-t "${libs[@]}" -o "$tmp/$lang" > "$tmp/$lang.trace" 2>&1 || { cat "$tmp/$lang.trace" >&2; exit 1; }
    check_trace "$tmp/$lang.trace"
    check_binary "$tmp/$lang"
done
mkdir "$tmp/consumer"
cp "$toolchain/test-libxml2.c" "$tmp/consumer/probe.c"
cat > "$tmp/consumer/CMakeLists.txt" <<'EOF'
cmake_minimum_required(VERSION 3.20)
project(xml_consumer C)
find_package(LibXml2 2.15.4 EXACT CONFIG REQUIRED PATHS "${LIBXML2_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe probe.c)
target_link_libraries(probe PRIVATE LibXml2::LibXml2)
target_link_options(probe PRIVATE -Wl,-t)
EOF
cmake -S "$tmp/consumer" -B "$tmp/build" -G Ninja "${args[@]}" "-DLIBXML2_PREFIX=$prefix" \
    "-DLIBXML2_ZLIB_LIBRARY=$zliblib" "-DLIBXML2_ZLIB_HEADER_DIR=$zlibinc"
cmake --build "$tmp/build" > "$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace" >&2; exit 1; }
check_trace "$tmp/cmake.trace"
check_binary "$tmp/build/probe"
echo "libxml2 $mode : consommation ordinaire ; aucun test console"
