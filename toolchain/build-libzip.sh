#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
toolchain=$(cd "$(dirname "$0")" && pwd -P)
source "$toolchain/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 4 ] || { echo "Usage : $0 MODE SDK ARCHIVE OUT" >&2; exit 2; }
mode=$1 sdk=$2 archive=$3 out=$4
for path in "$sdk" "$archive" "$out"; do [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || exit 2; done
test "$(realpath -e "$sdk")" = "$sdk"
test "$(realpath -e "$archive")" = "$archive"
test "$(realpath -m "$out")" = "$out"
test ! -e "$out" && test ! -L "$out"
read -r version sha notice patchsha hostsha <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(*(j[k] for k in ("version","sha256","license_sha256","patch_sha256","host_zlib_manifest_sha256")))' "$toolchain/libzip.lock.json")"
patch="$toolchain/libzip-$version-entropy.patch"
printf '%s  %s\n' "$sha" "$archive" "$patchsha" "$patch" | sha256sum -c -
if [[ $mode != host ]]; then
 sdksha=$(sha256sum "$sdk/sdk-manifest.json" | cut -d' ' -f1)
 python3 -B "$toolchain/verify-orbis-sdk.py" --output "$sdk" --expect-manifest-sha256 "$sdksha"
fi
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH
case "$mode" in
 host) unset PS4_KIT_MODE; type=Release; zlib="$(dirname "$sdk")/ps4-kit-zlib/$hostsha/host"; role=host; args=(-DCMAKE_C_COMPILER=clang-$llvm_major)
    printf '%s  %s\n' "$hostsha" "$zlib/share/zlib-artifacts.sha256" | sha256sum -c -
    (cd "$zlib"; sha256sum --quiet -c share/zlib-artifacts.sha256);;
 debug|release) export PS4_KIT_MODE="$mode"; type=${mode^}; zlib="$sdk"; role=target
    args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake");;
 *) exit 2;;
esac
test "$(realpath -e "$zlib")" = "$zlib"
read -r bz2 xz zstd <<< "$(python3 -B "$toolchain/libzip-codec-providers.py" "$sdk" "$mode" | python3 -B -c 'import json,sys; roots=json.load(sys.stdin)["roots"]; print(roots["bzip2"],roots["liblzma"],roots["zstd"])')"
export PKG_CONFIG_LIBDIR="$zlib/lib/pkgconfig:$bz2/lib/pkgconfig:$xz/lib/pkgconfig:$zstd/lib/pkgconfig"
budget_patch="$toolchain/libzip-$version-codec-budget.patch"
budget_sha=$(python3 -B -c 'import json,sys; print(json.load(open(sys.argv[1]))["rich_codecs"]["patch_sha256"])' "$toolchain/libzip.lock.json")
printf '%s  %s\n' "$budget_sha" "$budget_patch" | sha256sum -c -
mkdir "$out"
python3 -B - "$toolchain/libzip.lock.json" "$role" "$out/zlib.sha256" <<'PYZLIB'
import json,sys
from pathlib import Path
lock,role,out=sys.argv[1:]
data=json.loads(Path(lock).read_text())["zlib_files"][role]
Path(out).write_text("".join(f"{sha}  {name}\n" for name,sha in sorted(data.items())))
PYZLIB
(cd "$zlib"; sha256sum --quiet -c "$out/zlib.sha256")
tar -xJf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/libzip-$version"
printf '%s  %s\n' "$notice" "$src/LICENSE" | sha256sum -c -
(cd "$src"; patch --batch --forward --fuzz=0 -p1 < "$patch"; patch --batch --forward --fuzz=0 -p1 < "$budget_patch")
cmake -S "$src" -B "$out/build" -G Ninja "${args[@]}" -DCMAKE_BUILD_TYPE="$type" \
    -DBUILD_SHARED_LIBS=OFF -DLIBZIP_DO_INSTALL=OFF -DBUILD_TOOLS=OFF -DBUILD_REGRESS=OFF \
    -DBUILD_OSSFUZZ=OFF -DBUILD_EXAMPLES=OFF -DBUILD_DOC=OFF \
    -DENABLE_COMMONCRYPTO=OFF -DENABLE_GNUTLS=OFF -DENABLE_OPENSSL=OFF -DENABLE_WINDOWS_CRYPTO=OFF \
    -DENABLE_BZIP2=ON -DENABLE_LZMA=ON -DENABLE_ZSTD=ON -DLIMIT_LZMA_WINDOW=67108864 \
    "-DBZIP2_LIBRARY_RELEASE=$bz2/lib/libbz2.a" "-DBZIP2_LIBRARY_DEBUG=$bz2/lib/libbz2.a" "-DBZIP2_INCLUDE_DIR=$bz2/include" \
    "-DLIBLZMA_LIBRARY=$xz/lib/liblzma.a" "-DLIBLZMA_LIBRARY_RELEASE=$xz/lib/liblzma.a" "-DLIBLZMA_LIBRARY_DEBUG=$xz/lib/liblzma.a" "-DLIBLZMA_INCLUDE_DIR=$xz/include" \
    "-Dzstd_STATIC_LIBRARY=$zstd/lib/libzstd.a" "-Dzstd_INCLUDE_DIR=$zstd/include" \
    -Dzstd_SHARED_LIBRARY:FILEPATH= -Dzstd_DLL:FILEPATH= \
    -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DZLIB_USE_STATIC_LIBS=ON \
    "-DZLIB_LIBRARY=$zlib/lib/libz.a" "-DZLIB_INCLUDE_DIR=$zlib/include" \
    "-DCMAKE_C_FLAGS=-fmacro-prefix-map=$src=libzip-$version"
python3 -B "$toolchain/libzip-codec-providers.py" "$sdk" "$mode" --cache "$out/build/CMakeCache.txt" --zlib "$zlib" >/dev/null
for macro in HAVE_LIBBZ2 HAVE_LIBLZMA HAVE_LIBZSTD; do
    grep -Eq "^#define $macro( 1)?$" "$out/build/config.h"
done
cmake --build "$out/build" --target zip --parallel "${JOBS:-4}"
prefix="$out/prefix"
mkdir -p "$prefix/include" "$prefix/lib/pkgconfig" "$prefix/lib/cmake/libzip" "$prefix/share/licenses/libzip"
cp "$out/build/lib/libzip.a" "$prefix/lib/"
cp "$src/lib/zip.h" "$out/build/zipconf.h" "$prefix/include/"
cp "$src/LICENSE" "$prefix/share/licenses/libzip/"
python3 -B - "$src" "$prefix/share/licenses/libzip/SipHash-CC0.txt" "$toolchain/libzip.lock.json" <<'PYNOTICE'
import hashlib,json,sys
from pathlib import Path
src,out,lock=map(Path,sys.argv[1:])
notice=b"".join((src/"lib"/name).read_bytes().split(b"*/",1)[0]+b"*/\n" for name in ("siphash.c","siphash.h"))
assert hashlib.sha256(notice).hexdigest()==json.loads(lock.read_text())["siphash_notice_sha256"]
out.write_bytes(notice)
PYNOTICE

cp "$toolchain/libzip.lock.json" "$prefix/share/"
cp "$out/zlib.sha256" "$prefix/share/libzip-zlib.sha256"
printf '%s\n' "$mode" > "$prefix/share/libzip-profile"
if [[ $mode != host ]]; then
 printf '%s  %s\n' "$sdksha" "$sdk/sdk-manifest.json" | sha256sum -c -
 printf '%s\n' "$sdksha" > "$prefix/share/sdk-manifest.sha256"
fi
llvm-nm-$llvm_major --undefined-only "$prefix/lib/libzip.a" > "$out/undefined.txt"
grep -Eq ' U getrandom$' "$out/undefined.txt"
if grep -Eq ' U (arc4random(_buf)?|rand|random|srand|srandom|zip_random_uint32|EVP_.*)$' "$out/undefined.txt"; then
    echo "Libzip: dépendance ou source d'aléa inattendue" >&2; exit 1
fi
cat > "$prefix/lib/pkgconfig/libzip.pc" <<PC
prefix=\${pcfiledir}/../..
libdir=\${prefix}/lib
includedir=\${prefix}/include
Name: libzip
Description: PS4 Kit libzip (store/deflate/bzip2/lzma/xz/zstd)
Version: $version
Requires.private: zlib = 1.4, bzip2 = 1.0.8, liblzma = 5.8.5, libzstd = 1.6.0
Libs: -L\${libdir} -lzip
Cflags: -I\${includedir}
PC
cp "$toolchain/libzip-config.cmake" "$prefix/lib/cmake/libzip/"
cat > "$out/version.cmake" <<CMAKE
include(CMakePackageConfigHelpers)
write_basic_package_version_file("$prefix/lib/cmake/libzip/libzip-config-version.cmake" VERSION $version COMPATIBILITY ExactVersion)
CMAKE
cmake -P "$out/version.cmake"
(
 cd "$prefix"
 test -z "$(find . -type l -print -quit)"
 find . -type f ! -path './share/libzip-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/libzip-artifacts.sha256
)
echo "libzip $mode : fournisseur préparé, qualification séparée obligatoire"
