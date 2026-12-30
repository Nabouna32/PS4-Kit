#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[[ $# == 4 ]] || { echo "Usage: $0 MODE SDK PREFIX CREATE_FSELF" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$3 fself=$4
toolchain=$(cd "$(dirname "$0")" && pwd)
case "$mode" in host|debug|release) ;; *) exit 2;; esac
test "$(cat "$prefix/share/libnfs-profile")" = "$mode"
(
    cd "$prefix"
    test -z "$(find . -type l -print -quit)"
    test "$(find . -type f ! -path './share/libnfs-artifacts.sha256' -printf '.' | wc -c)" = "$(wc -l < share/libnfs-artifacts.sha256)"
    sha256sum --quiet -c share/libnfs-artifacts.sha256
)
export PKG_CONFIG_PATH= PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
unset PKG_CONFIG_SYSROOT_DIR
pkg-config --exact-version=5.0.2 libnfs
test "$(realpath "$(pkg-config --path libnfs)")" = "$(realpath "$prefix/lib/pkgconfig/libnfs.pc")"
read -r -a cflags <<< "$(pkg-config --static --cflags libnfs)"
read -r -a libs <<< "$(pkg-config --static --libs libnfs)"
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
if [[ "$mode" == host ]]; then
    unset PS4_KIT_MODE
else
    export PS4_KIT_MODE="$mode"
fi
qualify() {
    local name=$1
    if [[ "$mode" == host ]]; then
        timeout 15 "$name"
    else
        llvm-nm-${llvm_major} --defined-only "$name" > "$name.symbols"
        for symbol in nfs_init_context nfs_destroy_context nfs_parse_url_full nfs_set_version; do
            grep -E " T ${symbol}$" "$name.symbols"
        done
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$name" -out="$name.oelf" --eboot "$name.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$name.oelf" -P "$sdk/cmake/check-oelf.cmake"
        sha256sum "$name.oelf"
    fi
}
for lang in c cpp; do
    if [[ "$lang" == c ]]; then
        xlang=c; std=c11; driver="$sdk/bin/ps4-kit-cc"
        [[ "$mode" != host ]] || driver=clang-${llvm_major}
    else
        xlang=c++; std=c++20; driver="$sdk/bin/ps4-kit-c++"
        [[ "$mode" != host ]] || driver=clang++-${llvm_major}
    fi
    name="$out/probe-$mode-$lang"
    "$driver" -std="$std" -x "$xlang" -UNDEBUG "${cflags[@]}" -c "$toolchain/test-libnfs-5.c" -o "$name.o"
    "$driver" "$name.o" -Wl,-t "${libs[@]}" -o "$name" > "$out/$lang-link.log" 2>&1 || { cat "$out/$lang-link.log" >&2; exit 1; }
    selected=$(grep -m1 -E '/libnfs.a(\(|$)' "$out/$lang-link.log" | sed 's/(.*$//')
    test "$(realpath "$selected")" = "$(realpath "$prefix/lib/libnfs.a")"
    qualify "$name"
done
mkdir "$out/consumer"
cp "$toolchain/test-libnfs-5.c" "$out/consumer/probe.c"
cat > "$out/consumer/CMakeLists.txt" <<'EOF'
cmake_minimum_required(VERSION 3.20)
project(libnfs_consumer LANGUAGES C)
find_package(libnfs 5.0.2 EXACT CONFIG REQUIRED PATHS "${LIBNFS_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe probe.c)
target_compile_features(probe PRIVATE c_std_11)
target_compile_options(probe PRIVATE -UNDEBUG)
target_link_libraries(probe PRIVATE libnfs::nfs)
EOF
args=()
if [[ "$mode" != host ]]; then
    args+=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}")
else
    args+=("-DCMAKE_C_COMPILER=clang-${llvm_major}")
fi
cmake -S "$out/consumer" -B "$out/build" -G Ninja "${args[@]}" "-DLIBNFS_PREFIX=$prefix"
cmake --build "$out/build"
qualify "$out/build/probe"
printf 'PASS libnfs %s C/C++/CMake; aucun montage ni accès réseau.\n' "$mode"
