#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
if [ "$#" != 4 ]; then
    echo "Usage: $0 MODE SDK PREFIX CREATE_FSELF" >&2
    exit 2
fi
mode=$1 sdk=$2 prefix=$3 fself=$4
toolchain=$(cd "$(dirname "$0")" && pwd)
case "$mode" in host|debug|release) ;; *) exit 2;; esac
test "$(cat "$prefix/share/expat-profile")" = "$mode"
(
    cd "$prefix"
    test -z "$(find . -type l -print -quit)"
    test "$(find . -type f ! -path './share/expat-artifacts.sha256' -printf '.' | wc -c)" = "$(wc -l < share/expat-artifacts.sha256)"
    sha256sum --quiet -c share/expat-artifacts.sha256
)
test -s "$prefix/lib/libexpat.a"
test -s "$prefix/include/expat.h"
test -s "$prefix/share/licenses/expat-COPYING"
export PKG_CONFIG_PATH= PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
unset PKG_CONFIG_SYSROOT_DIR
pkg-config --exact-version=2.11.0 expat
test "$(realpath "$(pkg-config --path expat)")" = "$(realpath "$prefix/lib/pkgconfig/expat.pc")"
read -r -a cflags <<< "$(pkg-config --static --cflags expat)"
read -r -a libs <<< "$(pkg-config --static --libs expat)"
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
else
    export PS4_KIT_MODE="$mode"
fi
run_host() {
    local rc=0 log="$out/host-probe.log"
    EXPAT_ENTROPY_DEBUG=1 timeout 30 "$1" > "$log" 2>&1 || rc=$?
    if grep -Fq 'expat: Entropy:' "$log"; then
        echo "Journalisation du sel interdite" >&2
        return 1
    fi
    cat "$log"
    return "$rc"
}
for lang in c cpp; do
    if [ "$lang" = c ]; then
        xlang=c; std=c11; driver="$sdk/bin/ps4-kit-cc"
        [ "$mode" != host ] || driver=clang-${llvm_major}
    else
        xlang=c++; std=c++20; driver="$sdk/bin/ps4-kit-c++"
        [ "$mode" != host ] || driver=clang++-${llvm_major}
    fi
    name="$out/probe-$mode-$lang"
    extra=(); extra_link=()
    if [ "$mode" = host ]; then
        extra+=(-DPS4KIT_TEST_ENTROPY_FAILURE=1)
        extra_link+=(-Wl,--wrap=getentropy)
    fi
    "$driver" -std="$std" -x "$xlang" "${extra[@]}" "${cflags[@]}" -c "$toolchain/test-expat.c" -o "$name.o"
    "$driver" "$name.o" -Wl,-t "${extra_link[@]}" "${libs[@]}" -o "$name" > "$out/$lang-link.log" 2>&1 || { cat "$out/$lang-link.log" >&2; exit 1; }
    selected=$(grep -m1 -E '/libexpat.a(\(|$)' "$out/$lang-link.log" | sed 's/(.*$//')
    test "$(realpath "$selected")" = "$(realpath "$prefix/lib/libexpat.a")"
    if [ "$mode" = host ]; then
        run_host "$name"
    else
        llvm-nm-${llvm_major} --defined-only "$name" > "$name.symbols"
        llvm-nm-${llvm_major} --defined-only "$prefix/lib/libexpat.a" > "$out/expat-archive.symbols"
        for symbol in XML_Parse XML_ParseBuffer XML_ResumeParser XML_SetHashSalt16Bytes XML_SetAllocTrackerMaximumAmplification; do
            grep -E " T ${symbol}$" "$out/expat-archive.symbols"
        done
        for symbol in XML_Parse XML_ParseBuffer XML_ResumeParser XML_SetHashSalt16Bytes XML_SetAllocTrackerMaximumAmplification getentropy; do
            grep -E " [Tt] ${symbol}$" "$name.symbols"
        done
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$name" -out="$name.oelf" --eboot "$name.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$name.oelf" -P "$sdk/cmake/check-oelf.cmake"
        sha256sum "$name.oelf"
    fi
done
# Qualifier l'interface CMake exportée et relocalisable, sans découverte hôte.
mkdir "$out/consumer"
cp "$toolchain/test-expat.c" "$out/consumer/probe.c"
cat > "$out/consumer/CMakeLists.txt" <<'EOF'
cmake_minimum_required(VERSION 3.20)
project(expat_consumer LANGUAGES C)
find_package(expat 2.11.0 EXACT CONFIG REQUIRED PATHS "${EXPAT_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe probe.c)
target_compile_features(probe PRIVATE c_std_11)
target_link_libraries(probe PRIVATE expat::expat)
if(EXPAT_HOST_TEST)
  target_compile_definitions(probe PRIVATE PS4KIT_TEST_ENTROPY_FAILURE=1)
  target_link_options(probe PRIVATE -Wl,--wrap=getentropy)
endif()
EOF
args=()
if [ "$mode" != host ]; then
    args+=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}")
else
    args+=("-DCMAKE_C_COMPILER=clang-${llvm_major}" "-DEXPAT_HOST_TEST=ON")
fi
cmake -S "$out/consumer" -B "$out/build" -G Ninja "${args[@]}" "-DEXPAT_PREFIX=$prefix"
cmake --build "$out/build"
if [ "$mode" = host ]; then
    run_host "$out/build/probe"
else
    OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$out/build/probe" -out="$out/probe-cmake.oelf" --eboot "$out/probe-cmake.eboot" --paid 0x3800000000000055 >/dev/null
    cmake -DOELF="$out/probe-cmake.oelf" -P "$sdk/cmake/check-oelf.cmake"
    sha256sum "$out/probe-cmake.oelf"
fi
