#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
sdk=$(realpath -e "$1")
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cd "$tmp"
cat > main.c <<'SRC'
extern const char *expensive(void);
int main(void) {
    PS4_KIT_DEBUG_ONLY(PS4_KIT_TRACE(expensive()));
    PS4_KIT_TRACE("optional-diagnostic-202");
    return 17;
}
SRC
echo 'const char *expensive(void) { return "test"; }' > helper.c
cp main.c main.cpp
cp helper.c helper.cpp
cat > CMakeLists.txt <<'SRC'
cmake_minimum_required(VERSION 3.20)
project(consumer C CXX)
add_executable(c main.c helper.c)
add_executable(cpp main.cpp helper.cpp)
find_package(PS4Kit CONFIG REQUIRED)
get_target_property(libs PS4Kit::Graphics INTERFACE_LINK_LIBRARIES)
file(WRITE "${CMAKE_BINARY_DIR}/libs" "${libs}")
SRC
check() {
    if [[ $mode == debug ]]; then
        grep -aq optional-diagnostic-202 "$1"
        nm -u "$1" | grep -w sceKernelDebugOutText
    else
        if grep -aq optional-diagnostic-202 "$1" || nm -u "$1" | grep -E 'sceKernelDebugOutText|expensive'; then exit 1; fi
    fi
}
for mode in debug release; do
    export PS4_KIT_MODE=$mode
    for ext in c cpp; do
        cc="$sdk/bin/ps4-kit-cc"
        if [[ $ext == cpp ]]; then cc="$sdk/bin/ps4-kit-c++"; fi
        "$cc" -c main.$ext -o "$mode-$ext.o"
        check "$mode-$ext.o"
        "$cc" "$mode-$ext.o" helper.$ext -o "$mode-$ext.elf"
        check "$mode-$ext.elf"
    done
    cmake -S . -B "$mode" -DCMAKE_TOOLCHAIN_FILE="$sdk/cmake/ps4-kit.cmake" -DCMAKE_BUILD_TYPE="${mode^}"
    cmake --build "$mode"
    check "$mode/c"
    check "$mode/cpp"
    dir="$sdk/lib"
    if [[ $mode == release ]]; then dir+=/release; fi
    grep -Fq "$dir/libps4kit-presenter.a" "$mode/libs"
    if grep -aq PS4_KIT_PRESENT_TIMING "$dir/libps4kit-presenter.a"; then
        test "$mode" = debug
    else
        test "$mode" = release
    fi
done
if cmake -S . -B debug -DCMAKE_BUILD_TYPE=Release >log 2>&1; then exit 1; fi
grep -q contradictoire log
if "$sdk/bin/ps4-kit-cc" debug-c.o helper.c -Wl,--gc-sections -o mixed >log 2>&1; then exit 1; fi
grep -q ps4_kit_debug_runtime log
echo 'PASS Debug/Release, C, C++, CMake, présentation et refus des mélanges'
