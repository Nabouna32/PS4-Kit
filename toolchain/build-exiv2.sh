#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
{ [ "$#" = 6 ] || [ "$#" = 8 ]; } || { echo "Usage : $0 MODE SDK ARCHIVE BROTLI ZLIB OUTPUT [rich EXPAT]" >&2; exit 2; }
mode=$1 sdk=$2 archive=$(realpath -e "$3") br=$(realpath -e "$4") zlib=$(realpath -e "$5") out=$6
toolchain=$(cd "$(dirname "$0")" && pwd)
feature=base; rich=OFF; expat_args=()
if [ "$#" = 8 ]; then
    test "$7" = rich
    feature=rich; rich=ON; ep=$(realpath -e "$8")
    grep -Fx "$mode" "$ep/share/expat-profile"
    (cd "$ep"; sha256sum --quiet -c share/expat-artifacts.sha256)
    expat_args=("-DEXIV2_EXPAT_ROOT=$ep")
fi
for path in "$sdk" "$archive" "$br" "$zlib" "$out"; do [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || exit 2; done
test ! -e "$out"
read -r version commit sha copying license <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["version"],j["commit"],j["sha256"],j["copying_sha256"],j["license_sha256"])' "$toolchain/exiv2.lock.json")"
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
grep -Fx "$mode" "$br/share/brotli-profile"
(cd "$br"; sha256sum --quiet -c share/brotli-artifacts.sha256)
mkdir "$out"
printf '%s\n' "$feature" > "$out/feature"
if [ "$feature" = rich ]; then
    sha256sum "$ep/share/expat-artifacts.sha256" | cut -d' ' -f1 > "$out/expat-manifest"
fi
bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib" > "$out/zlib-identity"
grep -Fx 'version 1.4' "$out/zlib-identity"
sha256sum "$br/share/brotli-artifacts.sha256" | cut -d' ' -f1 > "$out/brotli-manifest"
tar -xzf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/exiv2-$commit"
printf '%s  %s\n' "$copying" "$src/COPYING" "$license" "$src/LICENSE.txt" | sha256sum -c -
patch --fuzz=0 -p1 -d "$src" < "$toolchain/exiv2-0.28.9-orbis.patch"
if [ "$feature" = rich ]; then
    xmp_license=$(python3 -B -c 'import json,sys; print(json.load(open(sys.argv[1]))["xmpsdk_license_sha256"])' "$toolchain/exiv2.lock.json")
    printf '%s  %s\n' "$xmp_license" "$src/doc/COPYING-XMPSDK" | sha256sum -c -
    patch --fuzz=0 -p1 -d "$src" < "$toolchain/exiv2-0.28.9-rich.patch"
    patch --fuzz=0 -p1 -d "$src" < "$toolchain/exiv2-0.28.9-asf-metadata.patch"
fi
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
case "$mode" in
 host) unset PS4_KIT_MODE; cxx=clang++-${llvm_major}; args=(-DCMAKE_C_COMPILER=clang-${llvm_major} -DCMAKE_CXX_COMPILER=clang++-${llvm_major} -DCMAKE_BUILD_TYPE=Release);;
 debug|release) test "$zlib" = "$(realpath "$sdk")"; export PS4_KIT_MODE="$mode"; cxx="$sdk/bin/ps4-kit-c++"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
cat > "$out/iconv.cpp" <<'CPP'
#include <iconv.h>
int main() {
    iconv_t cd=iconv_open("UTF-8","ISO-8859-1");
    return iconv_close(cd);
}
CPP
"$cxx" -std=c++17 "$out/iconv.cpp" -Wl,-t -o "$out/iconv" > "$out/iconv.trace" 2>&1 || { cat "$out/iconv.trace"; exit 1; }
if grep -E '/libiconv[.](a|so)' "$out/iconv.trace"; then exit 1; fi
cmake -S "$src" -B "$out/build" -G Ninja "${args[@]}" \
    -DBUILD_SHARED_LIBS=OFF -DEXIV2_BUILD_SAMPLES=OFF -DEXIV2_BUILD_EXIV2_COMMAND=OFF -DEXIV2_BUILD_UNIT_TESTS=OFF -DEXIV2_BUILD_FUZZ_TESTS=OFF -DEXIV2_BUILD_DOC=OFF \
    -DEXIV2_ENABLE_PNG=ON -DEXIV2_ENABLE_BMFF=ON -DEXIV2_ENABLE_BROTLI=ON -DEXIV2_ENABLE_LENSDATA=ON \
    "-DEXIV2_ENABLE_XMP=$rich" -DEXIV2_ENABLE_EXTERNAL_XMP=OFF -DEXIV2_ENABLE_NLS=OFF -DEXIV2_ENABLE_WEBREADY=OFF -DEXIV2_ENABLE_CURL=OFF "-DEXIV2_ENABLE_VIDEO=$rich" -DEXIV2_ENABLE_INIH=OFF -DEXIV2_ENABLE_FILESYSTEM_ACCESS=OFF -DCONAN_AUTO_INSTALL=OFF \
    -DIconv_IS_BUILT_IN=TRUE -DCMAKE_REQUIRE_FIND_PACKAGE_Iconv=ON "-DEXIV2_BROTLI_ROOT=$br" \
    -DZLIB_USE_STATIC_LIBS=ON "-DZLIB_LIBRARY=$zlib/lib/libz.a" "-DZLIB_INCLUDE_DIR=$zlib/include" \
    "${expat_args[@]}" -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_INCLUDEDIR=include "-DCMAKE_INSTALL_PREFIX=$out/prefix"
cmake --build "$out/build" --parallel "${JOBS:-2}"
cmake --install "$out/build"
test -s "$out/prefix/lib/libexiv2.a"
