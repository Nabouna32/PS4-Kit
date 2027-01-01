#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
toolchain=$(cd "$(dirname "$0")" && pwd -P)
source "$toolchain/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 4 ] || { echo "Usage : $0 MODE SDK ARCHIVE OUT" >&2; exit 2; }
mode=$1 sdk=$2 archive=$3 out=$4
case "$mode" in host|debug|release) ;; *) exit 2;; esac
for path in "$sdk" "$archive" "$out"; do [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || exit 2; done
test "$(realpath -e "$sdk")" = "$sdk"
test "$(realpath -e "$archive")" = "$archive"
test "$(realpath -m "$out")" = "$out"
test ! -e "$out" && test ! -L "$out"
ogg="$(dirname "$sdk")/ps4-kit-xiph/active/$mode/ogg"
read -r version sha notice oggsha <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["version"],j["sha256"],j["license_sha256"],j["ogg_manifest_sha256"][sys.argv[2]])' "$toolchain/libtheora.lock.json" "$mode")"
printf '%s  %s\n' "$sha" "$archive" "$oggsha" "$ogg/share/ogg-artifacts.sha256" | sha256sum -c -
if [[ $mode != host ]]; then
 sdksha=$(sha256sum "$sdk/sdk-manifest.json" | cut -d' ' -f1)
 python3 -B "$toolchain/verify-orbis-sdk.py" --output "$sdk" --expect-manifest-sha256 "$sdksha"
fi
grep -Fx "$mode" "$ogg/share/ogg-profile"
python3 -B - "$ogg" "$oggsha" "$toolchain/../scripts/promote-provider.py" <<'PYOGG'
import runpy,sys
from pathlib import Path
root,identity,script=sys.argv[1:]
runpy.run_path(script)["verified_inventory"](Path(root),{"share/ogg-artifacts.sha256":identity})
PYOGG
mkdir "$out"
tar -xzf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/libtheora-$version"
printf '%s  %s\n' "$notice" "$src/COPYING" | sha256sum -c -
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH
export PKG_CONFIG_LIBDIR="$ogg/lib/pkgconfig"
pkg-config --exact-version=1.3.6 ogg
export AR=llvm-ar-${llvm_major} RANLIB=llvm-ranlib-${llvm_major} NM=llvm-nm-${llvm_major} STRIP=llvm-strip-${llvm_major}
args=()
if [ "$mode" = host ]; then
 unset PS4_KIT_MODE
 export CC=clang-${llvm_major} CFLAGS="-O2 -fPIC"
else
 export PS4_KIT_MODE="$mode" CC="$sdk/bin/ps4-kit-cc"
 args+=(--host=x86_64-unknown-freebsd12)
 if [ "$mode" = debug ]; then export CFLAGS="-g -O2 -fPIC"; else export CFLAGS="-O2 -fPIC"; fi
fi
export CFLAGS="$CFLAGS -fmacro-prefix-map=$src=libtheora-$version"
mkdir "$out/build"
(
 cd "$out/build"
 "$src/configure" "${args[@]}" --prefix=/usr --libdir=/usr/lib --disable-shared --enable-static --with-pic --disable-examples --disable-doc --disable-spec --enable-encode
 make -j"${JOBS:-4}"
 make install DESTDIR="$out/stage"
)
stage="$out/stage/usr"
prefix="$out/prefix"
mkdir -p "$prefix/include" "$prefix/lib/pkgconfig" "$prefix/lib/cmake/Theora" "$prefix/share/licenses/libtheora"
cp -R "$stage/include/theora" "$prefix/include/"
for name in theora theoradec theoraenc; do
 test -s "$stage/lib/lib$name.a"
 cp "$stage/lib/lib$name.a" "$prefix/lib/"
 cp "$stage/lib/pkgconfig/$name.pc" "$prefix/lib/pkgconfig/"
 sed -i -e 's|^prefix=.*$|prefix=${pcfiledir}/../..|' -e 's|^libdir=.*$|libdir=${prefix}/lib|' "$prefix/lib/pkgconfig/$name.pc"
 llvm-ar-${llvm_major} t "$prefix/lib/lib$name.a" >"$out/$name-members.txt"
 if grep -Ev '^[a-zA-Z0-9_.-]+[.]o$' "$out/$name-members.txt"; then exit 1; fi
 test -s "$out/$name-members.txt"
done
llvm-nm-${llvm_major} --undefined-only "$prefix/lib/"libtheora*.a >"$out/undefined.txt"
if grep -E '[[:space:]](vorbis_|SDL_|TIFF|png_)' "$out/undefined.txt"; then
 echo "Bibliothèque externe inattendue dans Theora" >&2; exit 1
fi
cp "$src/COPYING" "$prefix/share/licenses/libtheora/"
if [ -f "$src/AUTHORS" ]; then cp "$src/AUTHORS" "$prefix/share/licenses/libtheora/"; fi
cp "$toolchain/libtheora.lock.json" "$prefix/share/"
printf '%s\n' "$oggsha" >"$prefix/share/libtheora-ogg.identity"
if [[ $mode != host ]]; then
 printf '%s  %s\n' "$sdksha" "$sdk/sdk-manifest.json" | sha256sum -c -
 printf '%s\n' "$sdksha" >"$prefix/share/sdk-manifest.sha256"
fi
printf '%s\n' "$mode" >"$prefix/share/libtheora-profile"
cp "$toolchain/TheoraConfig.cmake" "$prefix/lib/cmake/Theora/"
cat >"$out/version.cmake" <<CMAKE
include(CMakePackageConfigHelpers)
write_basic_package_version_file("$prefix/lib/cmake/Theora/TheoraConfigVersion.cmake" VERSION $version COMPATIBILITY ExactVersion)
CMAKE
cmake -P "$out/version.cmake"
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
(
 cd "$prefix"
 test -z "$(find . -type l -print -quit)"
 find . -type f ! -path './share/libtheora-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/libtheora-artifacts.sha256
)
echo "Theora $mode : fournisseur statique préparé ; tests séparés obligatoires"
