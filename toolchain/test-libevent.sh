#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
toolchain=$(cd "$(dirname "$0")" && pwd -P)
source "$toolchain/orbis-runtime.lock"
major="${LLVM_VERSION%%.*}"
[ "$#" = 3 ] || { echo "Usage : $0 MODE SDK PREFIX" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$3
test "$(realpath -e "$prefix")" = "$prefix"
(cd "$prefix"; sha256sum --quiet -c share/libevent-artifacts.sha256)
grep -Fx "$mode" "$prefix/share/libevent-profile"
case "$mode" in
 host) unset PS4_KIT_MODE; cc=clang-$major; cxx=clang++-$major; args=(-DCMAKE_C_COMPILER="$cc" -DCMAKE_CXX_COMPILER="$cxx");;
 debug|release) export PS4_KIT_MODE="$mode"; cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"
   args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
for name in libevent libevent_core libevent_extra libevent_pthreads; do
  pkg-config --exact-version=2.1.13 "$name"
  test "$(realpath "$(pkg-config --path "$name")")" = "$prefix/lib/pkgconfig/$name.pc"
done
! pkg-config --exists libevent_openssl || { echo "TLS non qualifié exposé" >&2; exit 1; }
read -r -a flags <<< "$(pkg-config --static --cflags --libs libevent_extra libevent_pthreads)"
read -r -a legacy <<< "$(pkg-config --static --cflags --libs libevent)"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
verify() {
 local trace=$1 binary=$2 limb=$3 name line
 local libraries=(event_core event_extra event_pthreads)
 if [[ $limb == legacy ]]; then libraries=(event); fi
 for name in "${libraries[@]}"; do
  grep -F "/lib$name.a" "$trace" >/dev/null
  while IFS= read -r line; do
    test "$(realpath "${line%%(*}")" = "$prefix/lib/lib$name.a"
  done < <(grep -F "/lib$name.a" "$trace")
 done
 if [[ $limb == legacy ]]; then
   if grep -Eq '/libevent_(core|extra|pthreads)\.a' "$trace"; then exit 1; fi
 else
   if grep -F '/libevent.a' "$trace"; then exit 1; fi
 fi
 if [[ $mode == host ]]; then timeout 15 "$binary"
 else
   grep -F "$sdk/lib/libSceNet.so" "$trace"
   python3 -B "$toolchain/check-oelf-dynamic.py" "$binary"
   llvm-readelf-$major --dynamic "$binary" | grep -F 'libSceNet.so'
 fi
}
for lang in c cpp; do
 driver=$cc; std=c17; xlang=c
 if [[ $lang == cpp ]]; then driver=$cxx; std=c++20; xlang=c++; fi
 "$driver" -std="$std" -Wall -Wextra -Werror -UNDEBUG -x "$xlang" -c "$toolchain/test-libevent.c" -I"$prefix/include" -o "$tmp/$lang.o"
 "$driver" "$tmp/$lang.o" -Wl,-t "${flags[@]}" -o "$tmp/$lang" > "$tmp/$lang.trace" 2>&1 || { cat "$tmp/$lang.trace"; exit 1; }
 verify "$tmp/$lang.trace" "$tmp/$lang" modular
done
"$cc" -std=c17 -Wall -Wextra -Werror -UNDEBUG "$toolchain/test-libevent-legacy.c" -Wl,-t "${legacy[@]}" -o "$tmp/legacy" > "$tmp/legacy.trace" 2>&1 || { cat "$tmp/legacy.trace"; exit 1; }
verify "$tmp/legacy.trace" "$tmp/legacy" legacy
mkdir "$tmp/consumer"
cp "$toolchain/test-libevent.c" "$tmp/consumer/main.c"
cat > "$tmp/consumer/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(event_consumer C)
if(EXPECT_TLS)
 find_package(Libevent 2.1.13 EXACT CONFIG REQUIRED COMPONENTS openssl PATHS "${LIBEVENT_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
endif()
find_package(Libevent 2.1.13 EXACT CONFIG REQUIRED COMPONENTS core extra pthreads PATHS "${LIBEVENT_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe main.c)
target_compile_options(probe PRIVATE -UNDEBUG)
target_link_libraries(probe PRIVATE libevent::extra libevent::pthreads)
target_link_options(probe PRIVATE -Wl,-t)
CMAKE
cmake -S "$tmp/consumer" -B "$tmp/build" -G Ninja "${args[@]}" "-DLIBEVENT_PREFIX=$prefix"
cmake --build "$tmp/build" > "$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace"; exit 1; }
verify "$tmp/cmake.trace" "$tmp/build/probe" modular
cmake --build "$tmp/build" | grep -F 'ninja: no work to do'
if cmake -S "$tmp/consumer" -B "$tmp/build" -DEXPECT_TLS=ON > "$tmp/tls.log" 2>&1; then
 echo "Composant TLS absent accepté" >&2; exit 1
fi
grep -F 'does not contain a openssl component' "$tmp/tls.log"
echo "Libevent $mode : C/C++/CMake et archive legacy qualifiés"
