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
read -r version sha notice patchsha < <(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(*(j[k] for k in ("version","sha256","license_sha256","patch_sha256")))' "$toolchain/json-c.lock.json")
patch_file="$toolchain/json-c-0.19-orbis-probes.patch"
printf '%s  %s\n' "$sha" "$archive" "$patchsha" "$patch_file" | sha256sum -c -
mkdir "$out"
tar -xzf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/json-c-$version"
printf '%s  %s\n' "$notice" "$src/COPYING" | sha256sum -c -
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH
case "$mode" in
 host) unset PS4_KIT_MODE; args=(-DCMAKE_C_COMPILER=clang-"$major" -DCMAKE_BUILD_TYPE=Release);;
 debug|release) python3 -B "$toolchain/verify-orbis-sdk.py" --output "$sdk"; export PS4_KIT_MODE="$mode"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
patch -p1 --fuzz=0 -d "$src" < "$patch_file"
prefix="$out/prefix"
cmake -S "$src" -B "$out/build" -G Ninja "${args[@]}" \
  -DBUILD_SHARED_LIBS=OFF -DBUILD_STATIC_LIBS=ON -DBUILD_TESTING=OFF -DBUILD_APPS=OFF \
  -DDISABLE_EXTRA_LIBS=ON -DENABLE_RDRAND=OFF -DENABLE_THREADING=ON \
  -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_INCLUDEDIR=include "-DCMAKE_INSTALL_PREFIX=$prefix"
if [[ $mode != host ]]; then
 for macro in HAVE_DECL_INFINITY HAVE_DECL_ISINF HAVE_DECL_ISNAN HAVE_DECL_NAN HAVE_SNPRINTF HAVE_GETRANDOM; do
   grep -Eq "^#define $macro( |$)" "$out/build/config.h" || { echo "Contrat SDK absent : $macro" >&2; exit 1; }
 done
fi
cmake --build "$out/build" --parallel "${JOBS:-4}"
cmake --install "$out/build"
test -s "$prefix/lib/libjson-c.a"
mkdir -p "$prefix/share/licenses/json-c"
cp "$src/COPYING" "$prefix/share/licenses/json-c/"
cp "$toolchain/json-c.lock.json" "$patch_file" "$prefix/share/"
printf '%s\n' "$mode" > "$prefix/share/json-c-profile"
if [[ $mode != host ]]; then sha256sum "$sdk/sdk-manifest.json" | cut -d' ' -f1 > "$prefix/share/sdk-manifest.sha256"; fi
pc="$prefix/lib/pkgconfig/json-c.pc"
test -f "$pc"
sed -i 's|^prefix=.*$|prefix=${pcfiledir}/../..|;s|^exec_prefix=.*$|exec_prefix=${prefix}|;s|^libdir=.*$|libdir=${prefix}/lib|;s|^includedir=.*$|includedir=${prefix}/include|' "$pc"
cat > "$prefix/lib/cmake/json-c/json-c-config-version.cmake" <<'CMAKE'
set(PACKAGE_VERSION "0.19")
if(PACKAGE_FIND_VERSION VERSION_EQUAL PACKAGE_VERSION)
  set(PACKAGE_VERSION_EXACT TRUE)
  set(PACKAGE_VERSION_COMPATIBLE TRUE)
else()
  set(PACKAGE_VERSION_COMPATIBLE FALSE)
endif()
CMAKE
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
(cd "$prefix"; test -z "$(find . -type l -print -quit)"
 test -z "$(find . -name '*.so*' -print -quit)"
 find . -type f ! -path './share/json-c-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/json-c-artifacts.sha256)
