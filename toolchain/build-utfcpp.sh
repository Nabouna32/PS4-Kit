#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 2 ] || { echo "Usage : $0 ARCHIVE OUTPUT" >&2; exit 2; }
archive=$(realpath -e "$1") out=$2
toolchain=$(cd "$(dirname "$0")" && pwd)
[[ "$out" =~ ^/[a-zA-Z0-9._/-]+$ ]]
test ! -e "$out"
read -r version commit sha notice <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["version"],j["commit"],j["sha256"],j["license_sha256"])' "$toolchain/utfcpp.lock.json")"
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
mkdir "$out"
tar -xzf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/utfcpp-$commit"
printf '%s  %s\n' "$notice" "$src/LICENSE" | sha256sum -c -
export LC_ALL=C
unset PS4_KIT_MODE CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
cmake -S "$src" -B "$out/build" -G Ninja -DCMAKE_CXX_COMPILER=clang++-${llvm_major} \
    -DUTF8CPP_ENABLE_TESTS=OFF -DUTF8CPP_ENABLE_BENCHMARKS=OFF -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_DATAROOTDIR=share "-DCMAKE_INSTALL_PREFIX=$out/prefix"
cmake --install "$out/build"
prefix="$out/prefix"
diff -r "$src/source" "$prefix/include/utf8cpp"
mkdir -p "$prefix/share/licenses/utfcpp" "$prefix/lib/pkgconfig"
cp "$src/LICENSE" "$prefix/share/licenses/utfcpp/"
cp "$toolchain/utfcpp.lock.json" "$prefix/share/"
printf '%s\n' header-only > "$prefix/share/utfcpp-profile"
cat > "$prefix/lib/pkgconfig/utf8cpp.pc" <<'PC'
prefix=${pcfiledir}/../..
includedir=${prefix}/include/utf8cpp
Name: utf8cpp
Description: UtfCpp UTF-8 conversion headers
Version: 4.2.1
Cflags: -I${includedir}
Libs:
PC
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/share/utf8cpp/cmake" || true)"
(
 cd "$prefix"
 test -z "$(find . -type l -print -quit)"
 test -z "$(find . -type f \( -name '*.a' -o -name '*.so*' \) -print -quit)"
 find . -type f ! -path './share/utfcpp-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/utfcpp-artifacts.sha256
)
