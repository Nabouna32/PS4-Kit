#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 5 ] || { echo "Usage : $0 MODE SDK PREFIX FMT CREATE_FSELF" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$(realpath -e "$3") fmt=$(realpath -e "$4") fself=$5
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$prefix/share/spdlog-profile"
grep -Fx "$mode" "$fmt/share/fmt-profile"
(cd "$prefix"; sha256sum --quiet -c share/spdlog-artifacts.sha256)
(cd "$fmt"; sha256sum --quiet -c share/fmt-artifacts.sha256)
sha256sum "$fmt/share/fmt-artifacts.sha256" | cut -d' ' -f1 | cmp - "$prefix/share/spdlog-fmt-manifest.sha256"
test ! -d "$prefix/include/spdlog/fmt/bundled"
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$fmt/lib/pkgconfig"
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
pkg-config --exact-version=1.17.0 spdlog
pkg-config --exact-version=12.2.1 fmt
test "$(realpath "$(pkg-config --path spdlog)")" = "$prefix/lib/pkgconfig/spdlog.pc"
test "$(realpath "$(pkg-config --path fmt)")" = "$fmt/lib/pkgconfig/fmt.pc"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
case "$mode" in
 host) unset PS4_KIT_MODE; cxx=clang++-${llvm_major}; args=(-DCMAKE_CXX_COMPILER=clang++-${llvm_major});;
 debug|release) export PS4_KIT_MODE="$mode"; cxx="$sdk/bin/ps4-kit-c++"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
check() {
    local trace=$1 binary=$2 profile=$3 archive selected
    local archives=("$fmt/lib/libfmt.a")
    if [ "$profile" = compiled ]; then archives+=("$prefix/lib/libspdlog.a")
    elif grep -E '/libspdlog[.]a(\(|$)' "$trace"; then exit 1; fi
    for archive in "${archives[@]}"; do
        selected=$(grep -m1 -E "/${archive##*/}(\\(|$)" "$trace" | sed 's/(.*$//')
        test "$(realpath "$selected")" = "$archive"
    done
    if [ "$mode" = host ]; then "$binary" "$tmp/$(basename "$binary").log"
    else
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$binary" -out="$binary.oelf" --eboot "$binary.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$binary.oelf" -P "$sdk/cmake/check-oelf.cmake"
        python3 -B "$toolchain/check-oelf-dynamic.py" "$binary.oelf"
    fi
}
read -r -a cflags <<< "$(pkg-config --static --cflags spdlog)"
read -r -a libs <<< "$(pkg-config --static --libs spdlog)"
for std in c++17 c++20; do
    "$cxx" -std="$std" -Wall -Wextra -Werror "${cflags[@]}" "$toolchain/test-spdlog.cpp" -Wl,-t "${libs[@]}" -o "$tmp/$std" >"$tmp/$std.trace" 2>&1 || { cat "$tmp/$std.trace"; exit 1; }
    check "$tmp/$std.trace" "$tmp/$std" compiled
done
mkdir "$tmp/consumer"
cp "$toolchain/test-spdlog.cpp" "$tmp/consumer/"
cat >"$tmp/consumer/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(spdlog_consumer CXX)
find_package(spdlog 1.17.0 EXACT CONFIG REQUIRED PATHS "${SPDLOG_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe_compiled test-spdlog.cpp)
target_compile_features(probe_compiled PRIVATE cxx_std_17)
target_link_libraries(probe_compiled PRIVATE spdlog::spdlog)
target_link_options(probe_compiled PRIVATE -Wl,-t)
add_executable(probe_header test-spdlog.cpp)
target_compile_features(probe_header PRIVATE cxx_std_17)
target_link_libraries(probe_header PRIVATE spdlog::spdlog_header_only)
target_link_options(probe_header PRIVATE -Wl,-t)
CMAKE
cmake -G Ninja -S "$tmp/consumer" -B "$tmp/build" "${args[@]}" "-DSPDLOG_PREFIX=$prefix" "-DSPDLOG_FMT_ROOT=$fmt"
for profile in compiled header; do
    cmake --build "$tmp/build" --target "probe_$profile" >"$tmp/$profile-cmake.trace" 2>&1 || { cat "$tmp/$profile-cmake.trace"; exit 1; }
    check "$tmp/$profile-cmake.trace" "$tmp/build/probe_$profile" "$profile"
done
if [ "$mode" != host ]; then
    for protocol in tcp udp; do
        printf '#include <spdlog/sinks/%s_sink.h>\n' "$protocol" >"$tmp/network.cpp"
        if "$cxx" -std=c++17 "${cflags[@]}" -fsyntax-only "$tmp/network.cpp" >"$tmp/network.log" 2>&1; then
            echo "Sink réseau Orbis accepté à tort" >&2; exit 1
        fi
        grep -F 'spdlog: sink réseau Orbis non qualifié' "$tmp/network.log"
    done
fi
echo "spdlog $mode C++17/C++20/CMake/header-only : PASS"
