#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source_dir=$(realpath "$(dirname "$0")")
sdk=$(realpath -e "$1")
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cp "$(dirname "$0")/test-videodec2.c" "$tmp/video.c"
cp "$source_dir/test-keyboard.c" "$tmp/keyboard.c"
cp "$source_dir/test-volumes.c" "$tmp/volumes.c"
cp "$source_dir/../samples/ime-edit/main.cpp" "$tmp/ime.cpp"
cp "$source_dir/../samples/mouse-check/main.c" "$tmp/mouse.c"
cp "$source_dir/../samples/mouse-check/phase_metrics.h" "$tmp/phase_metrics.h"
cd "$tmp"
cp volumes.c volumes.cpp
cp keyboard.c keyboard.cpp
cp video.c video.cpp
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
foreach(ext c cpp)
    add_executable(volumes_${ext} volumes.${ext})
    target_link_libraries(volumes_${ext} PRIVATE PS4Kit::Volumes)
    add_executable(keyboard_${ext} keyboard.${ext})
    target_link_libraries(keyboard_${ext} PRIVATE PS4Kit::Keyboard -lScePad)
    add_executable(video_${ext} video.${ext})
    target_link_libraries(video_${ext} PRIVATE PS4Kit::Videodec2)
endforeach()
add_executable(ime ime.cpp)
target_link_libraries(ime PRIVATE PS4Kit::Ime)
add_executable(mouse mouse.c)
target_link_libraries(mouse PRIVATE PS4Kit::Mouse)
get_target_property(volume_lib PS4Kit::Volumes INTERFACE_LINK_LIBRARIES)
file(WRITE "${CMAKE_BINARY_DIR}/volume_lib" "${volume_lib}")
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
    for driver in ps4-kit-cc ps4-kit-c++; do
        lang=c
        if [[ $driver == ps4-kit-c++ ]]; then lang=c++; fi
        "$sdk/bin/$driver" -x "$lang" -fsyntax-only "$source_dir/test-capabilities.c"
        "$sdk/bin/$driver" -x "$lang" "$source_dir/test-mdns.c" -o "$mode-$driver-mdns.elf"
        "$sdk/bin/$driver" -x "$lang" -Wall -Wextra -Werror "$source_dir/test-mdns-transport.c" -o "$mode-$driver-mdns-transport.elf"
        "$sdk/bin/$driver" -x "$lang" "$source_dir/test-lifecycle.c" -lSceSysmodule -lSceUserService -o "$mode-$driver-lifecycle.elf"
        "$sdk/bin/$driver" -x "$lang" "$source_dir/test-pixels.c" -o "$mode-$driver-pixels.elf"
        "$sdk/bin/$driver" -x "$lang" "$source_dir/test-pcm.c" -o "$mode-$driver-pcm.elf"
        "$sdk/bin/$driver" -x "$lang" "$source_dir/test-pad.c" -o "$mode-$driver-pad.elf"
        "$sdk/bin/$driver" -x "$lang" "$source_dir/test-firmware.c" -o "$mode-$driver-firmware.elf"
        "$sdk/bin/$driver" -x "$lang" -Wall -Wextra -Werror "$source_dir/test-memory-capacity-abi.c" -o "$mode-$driver-memory.elf"
        "$sdk/bin/$driver" -x "$lang" -Wall -Wextra -Werror "$source_dir/test-memory-info.c" -o "$mode-$driver-memory-info.elf"
        "$sdk/bin/$driver" -x "$lang" -ffp-contract=off -Wall -Wextra -Werror "$source_dir/test-audio-mix.c" -o "$mode-$driver-mix.elf"
        "$sdk/bin/$driver" -x "$lang" "$source_dir/test-audio.c" -lSceAudioOut -o "$mode-$driver-audio.elf"
        "$sdk/bin/$driver" -x "$lang" -Wall -Wextra -Werror "$source_dir/test-audio-port.c" -o "$mode-$driver-audio-port.elf"
        "$sdk/bin/$driver" -x "$lang" "$source_dir/test-volumes.c" -lps4kit-volumes -o "$mode-$driver-volumes.elf"
        for header in Net Http Ssl Keyboard CommonDialog ImeDialog MsgDialog; do
            echo "#include <orbis/$header.h>" | "$sdk/bin/$driver" -x "$lang" -fsyntax-only -
        done
        for first in orbis/Videodec2.h ps4-kit/videodec2.h; do
            "$sdk/bin/$driver" -x "$lang" -include "$first" -include orbis/Videodec2.h \
                -include ps4-kit/videodec2.h -Werror -fsyntax-only video.c
        done
    done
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
    for lib in SceImeDialog SceCommonDialog SceSysmodule SceUserService; do
        readelf -dW "$mode/ime" | grep -F "[lib${lib}.so]"
    done
    nm -u "$mode/ime" | grep -w sceImeDialogInit
    nm -u "$mode/ime" | grep -w sceImeDialogTerm
    for lib in SceMouse SceSysmodule SceUserService; do
        readelf -dW "$mode/mouse" | grep -F "[lib${lib}.so]"
    done
    for symbol in sceMouseInit sceMouseOpen sceMouseRead sceMouseClose; do
        nm -u "$mode/mouse" | grep -w "$symbol"
    done
    if readelf -dW "$mode/c" | grep -F '[libSceMouse.so]'; then exit 1; fi
    for ext in c cpp; do
        test "$(nm -u "$mode/keyboard_$ext" | grep -c sceKeyboard)" = 5
        nm -u "$mode/volumes_$ext" | grep -w _fstatfs
        if nm "$mode/$ext" | grep -w __wrap_fstatvfs; then exit 1; fi
        nm -u "$mode/keyboard_$ext" | grep -w scePadInit
        if readelf -dW "$mode/$ext" | grep -F '[libSceKeyboard.so]'; then exit 1; fi
        readelf -dW "$mode/video_$ext" | grep -F '[libSceVideodec2.so]'
        test "$(nm -u "$mode/video_$ext" | grep -c 'sceVideodec2')" = 9
        if readelf -dW "$mode/$ext" | grep -F '[libSceVideodec2.so]'; then exit 1; fi
    done
    dir="$sdk/lib"
    if [[ $mode == release ]]; then dir+=/release; fi
    grep -Fxq "$dir/libps4kit-volumes.a" "$mode/volume_lib"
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
