#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 4 ] || { echo "Usage : $0 MODE SDK ARCHIVE OUTPUT" >&2; exit 2; }
mode=$1 sdk=$(realpath -e "$2") archive=$(realpath -e "$3") out=$4
toolchain=$(cd "$(dirname "$0")" && pwd)
for path in "$sdk" "$archive" "$out"; do [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || exit 2; done
test ! -e "$out" && test ! -L "$out"
read -r version commit sha notice patch_sha entropy_backend <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["version"],j["commit"],j["sha512"],j["license_sha256"],j["patch_sha256"],j["entropy_backend"])' "$toolchain/crossguid.lock.json")"
printf '%s  %s\n' "$sha" "$archive" | sha512sum -c -
[[ "$entropy_backend" == getrandom ]]
patch="$toolchain/crossguid-$version-getrandom.patch"
printf '%s  %s\n' "$patch_sha" "$patch" | sha256sum -c -
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
flags=()
case "$mode" in
 host) unset PS4_KIT_MODE; cxx=clang++-${llvm_major}; flags=(-O2);;
 debug|release) export PS4_KIT_MODE="$mode"; cxx="$sdk/bin/ps4-kit-c++";;
 *) exit 2;;
esac
mkdir "$out"
tar -xzf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/crossguid-$commit"
printf '%s  %s\n' "$notice" "$src/LICENSE" | sha256sum -c -
grep -Fx "project(CrossGuid VERSION $version)" "$src/CMakeLists.txt"
patch --directory="$src" -p1 --fuzz=0 < "$patch"
# Un seul TU, pas de libuuid ni de postfix Debug différent du PC.
"$cxx" -std=c++17 -Wall -Wextra -Werror -fPIC -DGUID_GETRANDOM "${flags[@]}" -I"$src/include" -c "$src/src/guid.cpp" -o "$out/guid.o"
prefix="$out/prefix"
mkdir -p "$prefix/lib/pkgconfig" "$prefix/lib/cmake/crossguid" "$prefix/include/crossguid" "$prefix/share/licenses/crossguid"
llvm-ar-${llvm_major} rcsD "$prefix/lib/libcrossguid.a" "$out/guid.o"
llvm-nm-${llvm_major} -u "$prefix/lib/libcrossguid.a" > "$out/undefined-symbols.txt"
grep -Eq ' U getrandom$' "$out/undefined-symbols.txt"
! grep -Eq ' U (getentropy|uuid_generate)$' "$out/undefined-symbols.txt"
cp "$src/include/crossguid/guid.hpp" "$prefix/include/crossguid/"
cp "$src/LICENSE" "$prefix/share/licenses/crossguid/"
cp "$toolchain/crossguid.lock.json" "$prefix/share/"
cp "$toolchain/crossguid-config.cmake" "$toolchain/crossguid-config-version.cmake" "$prefix/lib/cmake/crossguid/"
cp "$toolchain/ps4-kit-sdk-compatibility.cmake" "$toolchain/verify-sdk-additive.py" "$prefix/lib/cmake/crossguid/"
printf '%s\n' "$mode" > "$prefix/share/crossguid-profile"
if [ "$mode" != host ]; then sha256sum "$sdk/sdk-manifest.json" | cut -d' ' -f1 > "$prefix/share/crossguid-sdk-manifest.sha256"; fi
cat > "$prefix/lib/pkgconfig/crossguid.pc" <<'PC'
prefix=${pcfiledir}/../..
libdir=${prefix}/lib
includedir=${prefix}/include

Name: crossguid
Description: Cross-platform C++ UUID library
Version: 0.2.3
Libs: -L${libdir} -lcrossguid
Cflags: -I${includedir}
PC
(
 cd "$prefix"
 test -z "$(find . -type l -print -quit)"
 find . -type f ! -path './share/crossguid-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/crossguid-artifacts.sha256
)
