#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
toolchain=$(cd "$(dirname "$0")" && pwd -P)
source "$toolchain/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 3 ] || { echo "Usage : $0 MODE SDK PREFIX" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$(realpath -e "$3")
case "$mode" in host|debug|release) ;; *) exit 2;; esac
ogg="$(dirname "$sdk")/ps4-kit-xiph/active/$mode/ogg"
(cd "$prefix"; sha256sum --quiet -c share/libtheora-artifacts.sha256)
(cd "$ogg"; sha256sum --quiet -c share/ogg-artifacts.sha256)
grep -Fx "$mode" "$prefix/share/libtheora-profile"
test "$(sha256sum "$ogg/share/ogg-artifacts.sha256" | cut -d' ' -f1)" = "$(cat "$prefix/share/libtheora-ogg.identity")"
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$ogg/lib/pkgconfig"
pkg-config --exact-version=1.2.0 theoraenc
pkg-config --exact-version=1.2.0 theoradec
pkg-config --exact-version=1.2.0 theora
read -r -a flags <<< "$(pkg-config --static --cflags --libs theoraenc)"
read -r -a legacy_flags <<< "$(pkg-config --static --cflags --libs theora)"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
if [ "$mode" = host ]; then
 unset PS4_KIT_MODE
 cc=clang-${llvm_major}; cxx=clang++-${llvm_major}
 args=(-DCMAKE_C_COMPILER="$cc")
else
 export PS4_KIT_MODE="$mode"
 cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"
 args=(-DCMAKE_TOOLCHAIN_FILE="$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}")
fi
check() {
 local trace=$1 binary=$2 profile=$3 archive root line
 local libraries=(theoraenc theoradec ogg)
 if [ "$profile" = legacy ]; then libraries=(theora); fi
 for archive in "${libraries[@]}"; do
  root=$prefix; if [ "$archive" = ogg ]; then root=$ogg; fi
  grep -F "/lib$archive.a" "$trace" >/dev/null
  while IFS= read -r line; do
   test "$(realpath "${line%%(*}")" = "$root/lib/lib$archive.a"
  done < <(grep -F "/lib$archive.a" "$trace")
 done
 if [ "$profile" = legacy ]; then
  ! grep -E '/libtheora(enc|dec)[.]a' "$trace" || return 1
 else
  ! grep -F '/libtheora.a' "$trace" || return 1
 fi
 if [ "$mode" = host ]; then timeout 15 "$binary"
 else python3 -B "$toolchain/check-oelf-dynamic.py" "$binary"; fi
}
for lang in c cpp; do
 driver=$cc; std=c17; xlang=c
 if [ "$lang" = cpp ]; then driver=$cxx; std=c++20; xlang=c++; fi
 "$driver" -std="$std" -Wall -Wextra -Werror -x "$xlang" "$toolchain/test-libtheora.c" -Wl,-t "${flags[@]}" -o "$tmp/$lang" > "$tmp/$lang.trace" 2>&1 || { cat "$tmp/$lang.trace"; exit 1; }
 check "$tmp/$lang.trace" "$tmp/$lang" modern
done
mkdir "$tmp/consumer"
cp "$toolchain/test-libtheora.c" "$tmp/consumer/main.c"
cat > "$tmp/consumer/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(theora_consumer C)
find_package(Theora 1.2.0 EXACT CONFIG REQUIRED PATHS "${THEORA_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe main.c)
target_link_libraries(probe PRIVATE Theora::theoraenc)
target_link_options(probe PRIVATE -Wl,-t)
CMAKE
cmake -G Ninja -S "$tmp/consumer" -B "$tmp/build" "${args[@]}" "-DTHEORA_PREFIX=$prefix" "-DTHEORA_OGG_ROOT=$ogg"
cmake --build "$tmp/build" >"$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace"; exit 1; }
check "$tmp/cmake.trace" "$tmp/build/probe" modern
cmake --build "$tmp/build" | grep -F 'ninja: no work to do'
cat >"$tmp/legacy.c" <<'C'
#include <theora/theora.h>
#include <assert.h>
int main(void) {
 theora_info info;
 theora_info_init(&info);
 assert(theora_version_number() != 0);
 theora_info_clear(&info);
 return 0;
}
C
"$cc" "$tmp/legacy.c" -Wl,-t "${legacy_flags[@]}" -o "$tmp/legacy" >"$tmp/legacy.trace" 2>&1 || { cat "$tmp/legacy.trace"; exit 1; }
check "$tmp/legacy.trace" "$tmp/legacy" legacy
echo "Theora $mode C/C++/CMake/legacy PASS ; exécution uniquement hôte"
