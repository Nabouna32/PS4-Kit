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
read -r commit sha notice < <(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(*(j[k] for k in ("commit","sha256","license_sha256")))' "$toolchain/xxhash.lock.json")
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
mkdir "$out"
tar -xzf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/xxHash-$commit"
printf '%s  %s\n' "$notice" "$src/LICENSE" | sha256sum -c -
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH
case "$mode" in
 host) unset PS4_KIT_MODE; args=(-DCMAKE_C_COMPILER=clang-"$major" -DCMAKE_BUILD_TYPE=Release);;
 debug|release) python3 -B "$toolchain/verify-orbis-sdk.py" --output "$sdk"; export PS4_KIT_MODE="$mode"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
prefix="$out/prefix"
cmake -S "$src/build/cmake" -B "$out/build" -G Ninja "${args[@]}" \
  -U DISPATCH -DBUILD_SHARED_LIBS=OFF -DXXHASH_BUILD_XXHSUM=OFF \
  -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DCMAKE_INSTALL_LIBDIR=lib \
  -DCMAKE_INSTALL_INCLUDEDIR=include "-DCMAKE_INSTALL_PREFIX=$prefix"
cmake --build "$out/build" --parallel "${JOBS:-4}"
cmake --install "$out/build"
test -s "$prefix/lib/libxxhash.a"
member=$(llvm-ar-"$major" t "$prefix/lib/libxxhash.a")
case "$mode:$member" in host:xxhash.c.o|debug:xxhash.c.obj|release:xxhash.c.obj) ;; *) echo "Membre d’archive inattendu : $member" >&2; exit 1 ;; esac
mkdir -p "$prefix/share/licenses/xxhash"
cp "$src/LICENSE" "$prefix/share/licenses/xxhash/"
cp "$toolchain/xxhash.lock.json" "$prefix/share/"
printf '%s\n' "$mode" > "$prefix/share/xxhash-profile"
if [[ $mode != host ]]; then sha256sum "$sdk/sdk-manifest.json" | cut -d' ' -f1 > "$prefix/share/sdk-manifest.sha256"; fi
mkdir -p "$prefix/lib/pkgconfig"
pc="$prefix/lib/pkgconfig/libxxhash.pc"
# CMake upstream génère un préfixe absolu ; seule la métadonnée est relocalisée.
sed -i 's|^prefix=.*$|prefix=${pcfiledir}/../..|' "$pc"
test "$(grep -c '^prefix=' "$pc")" = 1
test -z "$(find "$prefix" -type f -name xxhsum -print -quit)"
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
(cd "$prefix"; test -z "$(find . -type l -print -quit)"
 test -z "$(find . -name '*.so*' -print -quit)"
 find . -type f ! -path './share/xxhash-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/xxhash-artifacts.sha256)
