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
read -r commit sha notice copying patchsha < <(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(*(j[k] for k in ("commit","sha256","license_sha256","copying_sha256","patch_sha256")))' "$toolchain/libconfig.lock.json")
patch_file="$toolchain/libconfig-1.8.3-single-core.patch"
printf '%s  %s\n' "$sha" "$archive" "$patchsha" "$patch_file" | sha256sum -c -
mkdir "$out"
tar -xzf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/libconfig-$commit"
printf '%s  %s\n' "$notice" "$src/LICENSE" "$copying" "$src/COPYING.LIB" | sha256sum -c -
patch -p1 --fuzz=0 -d "$src" < "$patch_file"
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH
case "$mode" in
 host) unset PS4_KIT_MODE; args=(-DCMAKE_C_COMPILER=clang-"$major" -DCMAKE_CXX_COMPILER=clang++-"$major" -DCMAKE_BUILD_TYPE=Release);;
 debug|release) python3 -B "$toolchain/verify-orbis-sdk.py" --output "$sdk"; export PS4_KIT_MODE="$mode"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
prefix="$out/prefix"
cmake -S "$src" -B "$out/build" -G Ninja "${args[@]}" \
  -DBUILD_SHARED_LIBS=OFF -DBUILD_EXAMPLES=OFF -DBUILD_TESTS=OFF -DBUILD_FUZZERS=OFF -DBUILD_CXX=ON \
  -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_INCLUDEDIR=include "-DCMAKE_INSTALL_PREFIX=$prefix"
cmake --build "$out/build" --parallel "${JOBS:-4}"
cmake --install "$out/build"
test -s "$prefix/lib/libconfig.a" && test -s "$prefix/lib/libconfig++.a"
# Les deux interfaces utilisent un seul moteur C. Le contrat C++ exporté
# doit dépendre de l'archive C au lieu d'y incorporer une seconde copie.
test "$(llvm-ar-"$major" t "$prefix/lib/libconfig++.a" | wc -l)" = 1
mkdir -p "$prefix/share/licenses/libconfig" "$prefix/lib/pkgconfig"
cp "$src/LICENSE" "$src/COPYING.LIB" "$prefix/share/licenses/libconfig/"
cp "$toolchain/libconfig.lock.json" "$patch_file" "$prefix/share/"
printf '%s\n' "$mode" > "$prefix/share/libconfig-profile"
if [[ $mode != host ]]; then sha256sum "$sdk/sdk-manifest.json" | cut -d' ' -f1 > "$prefix/share/sdk-manifest.sha256"; fi
cat > "$prefix/lib/pkgconfig/libconfig.pc" <<'PC'
prefix=${pcfiledir}/../..
libdir=${prefix}/lib
includedir=${prefix}/include
Name: libconfig
Description: Structured configuration files (C)
Version: 1.8.3
Libs: -L${libdir} -lconfig
Cflags: -I${includedir} -DLIBCONFIG_STATIC
PC
cat > "$prefix/lib/pkgconfig/libconfig++.pc" <<'PC'
prefix=${pcfiledir}/../..
libdir=${prefix}/lib
includedir=${prefix}/include
Name: libconfig++
Description: Structured configuration files (C++)
Version: 1.8.3
Requires: libconfig = 1.8.3
Libs: -L${libdir} -lconfig++
Cflags: -I${includedir} -DLIBCONFIG_STATIC -DLIBCONFIGXX_STATIC
PC
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
(cd "$prefix"; test -z "$(find . -type l -print -quit)"
 test -z "$(find . -name '*.so*' -print -quit)"
 find . -type f ! -path './share/libconfig-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/libconfig-artifacts.sha256)
