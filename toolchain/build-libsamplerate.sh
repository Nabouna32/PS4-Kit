#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
toolchain=$(cd "$(dirname "$0")" && pwd -P)
source "$toolchain/orbis-runtime.lock"
major="${LLVM_VERSION%%.*}"
[[ $# == 4 ]] || { echo "Usage : $0 MODE SDK ARCHIVE OUT" >&2; exit 2; }
mode=$1 sdk=$2 archive=$(realpath -e "$3") out=$4
for path in "$sdk" "$archive" "$out"; do [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || exit 2; done
[[ ! -e $out && ! -L $out ]] || { echo "Sortie existante" >&2; exit 2; }
read -r commit sha notice < <(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(*(j[k] for k in ("commit","sha256","license_sha256")))' "$toolchain/libsamplerate.lock.json")
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
mkdir "$out"
tar -xzf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/libsamplerate-$commit"
printf '%s  %s\n' "$notice" "$src/COPYING" | sha256sum -c -
mapfile -t patches < <(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(*(p["sha256"]+" "+p["path"] for p in j["patches"]),sep="\n")' "$toolchain/libsamplerate.lock.json")
[[ ${#patches[@]} == 2 ]]
for pair in "${patches[@]}"; do
 read -r hash path <<< "$pair"
 [[ $path =~ ^libsamplerate-0\.2\.2-[0-9a-f]{7}\.patch$ ]]
 printf '%s  %s\n' "$hash" "$toolchain/$path" | sha256sum -c -
 patch -p1 --fuzz=0 -d "$src" < "$toolchain/$path"
done
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH
case "$mode" in
 host) unset PS4_KIT_MODE; args=(-DCMAKE_C_COMPILER=clang-"$major" -DCMAKE_BUILD_TYPE=Release);;
 debug|release) python3 -B "$toolchain/verify-orbis-sdk.py" --output "$sdk"; export PS4_KIT_MODE="$mode"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
prefix="$out/prefix"
cmake -S "$src" -B "$out/build" -G Ninja "${args[@]}" \
  -DBUILD_SHARED_LIBS=OFF -DLIBSAMPLERATE_EXAMPLES=OFF -DBUILD_TESTING=OFF -DLIBSAMPLERATE_INSTALL=ON \
  -DLIBSAMPLERATE_ENABLE_SINC_FAST_CONVERTER=ON -DLIBSAMPLERATE_ENABLE_SINC_MEDIUM_CONVERTER=ON -DLIBSAMPLERATE_ENABLE_SINC_BEST_CONVERTER=ON \
  -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_INCLUDEDIR=include "-DCMAKE_INSTALL_PREFIX=$prefix"
if [[ $mode != host ]]; then
 for macro in CPU_CLIPS_POSITIVE CPU_CLIPS_NEGATIVE; do
   grep -Eq "^$macro:BOOL=FALSE$" "$out/build/CMakeCache.txt" || { echo "Clipping cible non attesté : $macro" >&2; exit 1; }
 done
fi
cmake --build "$out/build" --parallel "${JOBS:-4}"
cmake --install "$out/build"
test -s "$prefix/lib/libsamplerate.a"
mkdir -p "$prefix/share/licenses/libsamplerate"
cp "$src/COPYING" "$prefix/share/licenses/libsamplerate/"
cp "$toolchain/libsamplerate.lock.json" "$toolchain"/libsamplerate-0.2.2-*.patch "$prefix/share/"
printf '%s\n' "$mode" > "$prefix/share/libsamplerate-profile"
if [[ $mode != host ]]; then sha256sum "$sdk/sdk-manifest.json" | cut -d' ' -f1 > "$prefix/share/sdk-manifest.sha256"; fi
pc="$prefix/lib/pkgconfig/samplerate.pc"
test -f "$pc"
sed -i 's|^prefix=.*$|prefix=${pcfiledir}/../..|;s|^exec_prefix=.*$|exec_prefix=${prefix}|;s|^libdir=.*$|libdir=${prefix}/lib|;s|^includedir=.*$|includedir=${prefix}/include|' "$pc"
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
(cd "$prefix"; test -z "$(find . -type l -print -quit)"
 test -z "$(find . -name '*.so*' -print -quit)"
 find . -type f ! -path './share/libsamplerate-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/libsamplerate-artifacts.sha256)
