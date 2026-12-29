#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 7 ] || { echo "Usage : $0 MODE SDK ARCHIVE OUT JPEG LCMS2 ZLIB" >&2; exit 2; }
mode=$1 sdk=$(realpath -e "$2") archive=$(realpath -e "$3") out=$4 jpeg=$(realpath -e "$5") lcms=$(realpath -e "$6") zlib=$(realpath -e "$7")
toolchain=$(cd "$(dirname "$0")" && pwd)
for p in "$sdk" "$archive" "$out" "$jpeg" "$lcms" "$zlib"; do [[ "$p" =~ ^/[a-zA-Z0-9._/-]+$ ]] || exit 2; done
test ! -e "$out"
read -r version sha <<<"$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["version"],j["sha256"])' "$toolchain/libraw.lock.json")"
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
mkdir "$out"
for spec in "libjpeg-turbo:$jpeg:libjpeg:3.2.2" "lcms2:$lcms:lcms2:2.20"; do
 IFS=: read -r name root pc ver <<<"$spec"
 grep -Fx "$mode" "$root/share/$name-profile"
 (cd "$root"; sha256sum --quiet -c "share/$name-artifacts.sha256")
 test "$(PKG_CONFIG_PATH= PKG_CONFIG_LIBDIR="$root/lib/pkgconfig" pkg-config --modversion "$pc")" = "$ver"
 printf '%s  %s\n' "$(sha256sum "$root/share/$name-artifacts.sha256" | cut -d' ' -f1)" "$name" >>"$out/dependencies.sha256"
done
"$toolchain/check-zlib-provider.sh" "$mode" "$zlib" >"$out/zlib.identity"
cmp "$out/zlib.identity" "$jpeg/share/libjpeg-turbo-zlib.identity"
grep -Fx 'version 1.4' "$out/zlib.identity"
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH
export LC_ALL=C AR=llvm-ar-${llvm_major} RANLIB=llvm-ranlib-${llvm_major} NM=llvm-nm-${llvm_major}
args=()
case "$mode" in
 host) unset PS4_KIT_MODE; export CC=clang-${llvm_major} CXX=clang++-${llvm_major} CFLAGS="-O2 -g"; runtime="-lstdc++";;
 debug|release) export PS4_KIT_MODE="$mode"; test "$zlib" = "$sdk"; "$sdk/bin/ps4-kit-cc" --verify-sdk
   export CC="$sdk/bin/ps4-kit-cc" CXX="$sdk/bin/ps4-kit-c++" CFLAGS="-O0 -g"
   if [ "$mode" = release ]; then export CFLAGS="-O2 -DNDEBUG"; fi
   runtime="-lc++ -lc++abi"; args=(--host=x86_64-pc-freebsd12)
   printf '%s  sdk\n' "$(sha256sum "$sdk/sdk-manifest.json" | cut -d' ' -f1)" >>"$out/dependencies.sha256";;
 *) exit 2;;
esac
export CXXFLAGS="$CFLAGS -std=c++17 -pthread" CPPFLAGS="-I$jpeg/include -I$lcms/include -I$zlib/include"
export LDFLAGS="-L$jpeg/lib -L$lcms/lib -L$zlib/lib"
export PKG_CONFIG_LIBDIR="$jpeg/lib/pkgconfig:$lcms/lib/pkgconfig:$zlib/lib/pkgconfig"
tar -xzf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/LibRaw-$version"
python3 -B - "$toolchain/libraw.lock.json" "$src" <<'PY'
import hashlib,json,sys
from pathlib import Path
src=Path(sys.argv[2])
for name,sha in json.loads(Path(sys.argv[1]).read_text())["notices"].items():
    assert hashlib.sha256((src/name).read_bytes()).hexdigest()==sha, name
PY
mkdir "$out/build"
cd "$out/build"
"$src/configure" --build="$("$src/config.guess")" "${args[@]}" --prefix=/ --enable-static --disable-shared --disable-examples --disable-openmp --enable-jpeg --enable-zlib --enable-lcms --with-pic
grep -E '^CPPFLAGS[[:space:]]*=.*-DUSE_JPEG.*-DUSE_JPEG8.*-DUSE_ZLIB.*-DUSE_LCMS2' Makefile
make -j"${JOBS:-3}" lib/libraw_r.la
prefix="$out/prefix"
mkdir -p "$prefix/lib/pkgconfig" "$prefix/lib/cmake/libraw" "$prefix/include/libraw" "$prefix/share/licenses"
cp lib/.libs/libraw_r.a "$prefix/lib/"
cp "$src"/libraw/*.h "$prefix/include/libraw/"
if [ "$mode" = release ]; then llvm-strip-${llvm_major} --strip-debug "$prefix/lib/libraw_r.a"; fi
llvm-ranlib-${llvm_major} "$prefix/lib/libraw_r.a"
llvm-nm-${llvm_major} --defined-only --extern-only "$prefix/lib/libraw_r.a" >"$out/defined"
llvm-nm-${llvm_major} --undefined-only "$prefix/lib/libraw_r.a" >"$out/undefined"
for symbol in libraw_init libraw_open_buffer libraw_unpack libraw_dcraw_process libraw_dcraw_make_mem_image libraw_close; do grep -E " [Tt] $symbol$" "$out/defined"; done
for symbol in jpeg_mem_src cmsCreateTransform uncompress; do grep -E " U $symbol$" "$out/undefined"; done
if grep -E ' [Tt] (jpeg_mem_src|cmsCreateTransform|uncompress)$' "$out/defined"; then exit 1; fi
cp "$src"/{COPYRIGHT,LICENSE.LGPL,LICENSE.CDDL} "$prefix/share/licenses/"
cp "$toolchain/libraw.lock.json" "$prefix/share/"
cp "$out/dependencies.sha256" "$prefix/share/libraw-dependencies.sha256"
cp "$out/zlib.identity" "$prefix/share/libraw-zlib.identity"
printf '%s\n' "$mode" >"$prefix/share/libraw-profile"
printf '%s\n' 'thread-safe-static-jpeg-lcms2-zlib' >"$prefix/share/libraw-capability"
cat >"$prefix/lib/pkgconfig/libraw_r.pc" <<PC
prefix=\${pcfiledir}/../..
libdir=\${prefix}/lib
includedir=\${prefix}/include
Name: libraw_r
Description: LibRaw thread-safe static
Version: $version
Requires.private: libjpeg lcms2 zlib
Libs: -L\${libdir} -lraw_r
Libs.private: $runtime -lm -pthread
Cflags: -I\${includedir} -I\${includedir}/libraw
PC
# Le même fournisseur et la même archive pour les deux noms PC attendus.
sed 's/^Name: libraw_r$/Name: libraw/' "$prefix/lib/pkgconfig/libraw_r.pc" >"$prefix/lib/pkgconfig/libraw.pc"
cp "$toolchain/libraw-config.cmake" "$prefix/lib/cmake/libraw/libraw-config.cmake"
cp "$toolchain/ps4-kit-sdk-compatibility.cmake" "$toolchain/verify-sdk-additive.py" "$prefix/lib/cmake/libraw/"
cat >"$prefix/lib/cmake/libraw/libraw-config-version.cmake" <<PC
set(PACKAGE_VERSION "$version")
if(PACKAGE_FIND_VERSION STREQUAL PACKAGE_VERSION)
  set(PACKAGE_VERSION_EXACT TRUE)
  set(PACKAGE_VERSION_COMPATIBLE TRUE)
endif()
PC
(cd "$prefix"; find . -type f ! -path './share/libraw-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum >share/libraw-artifacts.sha256)
