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
read -r commit sha notice < <(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(*(j[k] for k in ("commit","sha256","license_sha256")))' "$toolchain/libyaml.lock.json")
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
mkdir "$out"
tar -xzf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/libyaml-$commit"
printf '%s  %s\n' "$notice" "$src/License" | sha256sum -c -
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH
case "$mode" in
 host) unset PS4_KIT_MODE; args=(-DCMAKE_C_COMPILER=clang-"$major" -DCMAKE_BUILD_TYPE=Release);;
 debug|release) python3 -B "$toolchain/verify-orbis-sdk.py" --output "$sdk"; export PS4_KIT_MODE="$mode"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
prefix="$out/prefix"
cmake -S "$src" -B "$out/build" -G Ninja "${args[@]}" \
  -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTING=OFF -DCMAKE_POSITION_INDEPENDENT_CODE=ON \
  -DINSTALL_LIB_DIR=lib -DINSTALL_INCLUDE_DIR=include -DINSTALL_CMAKE_DIR=lib/cmake/yaml \
  "-DCMAKE_INSTALL_PREFIX=$prefix"
cmake --build "$out/build" --parallel "${JOBS:-4}"
cmake --install "$out/build"
test -s "$prefix/lib/libyaml.a"
mkdir -p "$prefix/share/licenses/libyaml"
cp "$src/License" "$prefix/share/licenses/libyaml/"
cp "$toolchain/libyaml.lock.json" "$prefix/share/"
printf '%s\n' "$mode" > "$prefix/share/libyaml-profile"
if [[ $mode != host ]]; then sha256sum "$sdk/sdk-manifest.json" | cut -d' ' -f1 > "$prefix/share/sdk-manifest.sha256"; fi
mkdir -p "$prefix/lib/pkgconfig"
pc="$prefix/lib/pkgconfig/yaml-0.1.pc"
version=$(python3 -B -c 'import json,sys; print(json.load(open(sys.argv[1]))["version"])' "$toolchain/libyaml.lock.json")
sed -e 's|@prefix@|${pcfiledir}/../..|g' -e 's|@exec_prefix@|${prefix}|g' \
    -e 's|@includedir@|${prefix}/include|g' -e 's|@libdir@|${prefix}/lib|g' \
    -e "s|@PACKAGE_VERSION@|$version|g" "$src/yaml-0.1.pc.in" > "$pc"
! grep -Eq '@[A-Za-z_]+@' "$pc"
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
(cd "$prefix"; test -z "$(find . -type l -print -quit)"
 test -z "$(find . -name '*.so*' -print -quit)"
 find . -type f ! -path './share/libyaml-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/libyaml-artifacts.sha256)
