#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 4 ] || { echo "Usage: $0 MODE SDK PREFIX CREATE_FSELF" >&2; exit 2; }
mode=$1
sdk=$(realpath -e "$2")
prefix=$(realpath -e "$3")
fself=$4
probe="$(cd "$(dirname "$0")" && pwd)/test-libffi.c"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
(
    cd "$prefix"
    test -z "$(find . -type l -print -quit)"
    test "$(find . -type f ! -path './share/libffi-artifacts.sha256' -printf '.' | wc -c)" = "$(wc -l < share/libffi-artifacts.sha256)"
    sha256sum -c share/libffi-artifacts.sha256
)
grep -Fx "$mode" "$prefix/share/libffi-profile"
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
pkg-config --exact-version=3.8.3 libffi
test "$(realpath "$(pkg-config --path libffi)")" = "$prefix/lib/pkgconfig/libffi.pc"
test "$(realpath "$(pkg-config --variable=libdir libffi)")" = "$prefix/lib"
read -r -a flags <<< "$(pkg-config --static --cflags --libs libffi)"
cc=clang-${llvm_major}
cxx=clang++-${llvm_major}
cmake_args=()
defines=()
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    grep -Fx callbacks-host "$prefix/share/libffi-capability"
else
    case "$mode" in debug|release) ;; *) exit 2;; esac
    export PS4_KIT_MODE="$mode"
    grep -Fx call-only "$prefix/share/libffi-capability"
    test -x "$fself"
    llvm-nm-${llvm_major} --defined-only "$prefix/lib/libffi.a" > "$tmp/defined"
    llvm-nm-${llvm_major} --undefined-only "$prefix/lib/libffi.a" > "$tmp/undefined"
    if grep -Ei '[[:space:]](ffi_[^[:space:]]*closure[^[:space:]]*|ffi_tramp_[^[:space:]]*|ffi_call_go[^[:space:]]*|ffi_data_to_code_pointer|trampoline_code_table|mmap|mprotect|memfd_create)$' "$tmp/defined" "$tmp/undefined"; then
        exit 1
    fi
    cc="$sdk/bin/ps4-kit-cc"
    cxx="$sdk/bin/ps4-kit-c++"
    cmake_args=(-DCMAKE_TOOLCHAIN_FILE="$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}")
    defines=(-DPS4KIT_FFI_CALL_ONLY)
    grep -Fx '#define FFI_CLOSURES 0' "$prefix/include/ffitarget.h"
    printf '#include <ffi.h>\nvoid test(void) { void *p; ffi_closure *c = ffi_closure_alloc(8, &p); (void)c; }\n' > "$tmp/negative.c"
    if "$cc" -I"$prefix/include" -fsyntax-only -Werror=implicit-function-declaration "$tmp/negative.c" > "$tmp/negative.log" 2>&1; then
        echo "API closure visible" >&2; exit 1
    fi
    grep -E "undeclared (identifier|function).*ffi_closure|unknown type name.*ffi_closure" "$tmp/negative.log"
    printf '#include <stddef.h>\nextern void *ffi_closure_alloc(size_t,void **);\nint main(void) { void *p; return ffi_closure_alloc(8, &p) == 0; }\n' > "$tmp/negative.c"
    if "$cc" "$tmp/negative.c" "${flags[@]}" -o "$tmp/negative" > "$tmp/negative-link.log" 2>&1; then
        echo "Symbole closure lié" >&2; exit 1
    fi
    grep -E "undefined symbol: ffi_closure_alloc|undefined reference to .*ffi_closure_alloc" "$tmp/negative-link.log"
fi
check_binary() {
    local binary=$1
    if [ "$mode" = host ]; then
        timeout 30 "$binary"
    else
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$binary" -out="$binary.oelf" --eboot "$binary.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$binary.oelf" -P "$sdk/cmake/check-oelf.cmake"
        sha256sum "$binary.oelf"
    fi
}
for lang in c cpp; do
    driver=$cc; std=c11; xlang=c
    if [ "$lang" = cpp ]; then driver=$cxx; std=c++20; xlang=c++; fi
    "$driver" -std="$std" -Wall -Wextra -Werror "${defines[@]}" -I"$prefix/include" -x "$xlang" -c "$probe" -o "$tmp/$lang.o"
    "$driver" "$tmp/$lang.o" "${flags[@]}" -Wl,-t -o "$tmp/$lang" > "$tmp/$lang.trace" 2>&1
    grep '/libffi.a' "$tmp/$lang.trace"
    while IFS= read -r entry; do
        test "$(realpath "${entry%%(*}")" = "$prefix/lib/libffi.a"
    done < <(grep '/libffi.a' "$tmp/$lang.trace")
    check_binary "$tmp/$lang"
done
if [ "$mode" = host ]; then
    "$cc" -DPS4KIT_FFI_CALL_ONLY "$probe" "${flags[@]}" -o "$tmp/host-call-only"
    "$tmp/host-call-only"
    rc=0
    "$tmp/host-call-only" --closure || rc=$?
    test "$rc" = 6
fi
mkdir "$tmp/cmake"
cat > "$tmp/cmake/CMakeLists.txt" <<'EOF'
cmake_minimum_required(VERSION 3.20)
project(libffi_probe C)
find_package(libffi 3.8.3 EXACT CONFIG REQUIRED PATHS "${LIBFFI_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe "${PROBE}")
target_link_libraries(probe PRIVATE libffi::libffi)
if(NOT MODE STREQUAL "host")
  target_compile_definitions(probe PRIVATE PS4KIT_FFI_CALL_ONLY)
endif()
EOF
cmake -S "$tmp/cmake" -B "$tmp/cmake-build" -G Ninja -DLIBFFI_PREFIX="$prefix" -DPROBE="$probe" -DMODE="$mode" -DCMAKE_C_COMPILER="$cc" "${cmake_args[@]}"
cmake --build "$tmp/cmake-build" -v | tee "$tmp/cmake.log"
grep -F "$prefix/lib/libffi.a" "$tmp/cmake.log"
check_binary "$tmp/cmake-build/probe"
echo "libffi $mode: C/C++/CMake qualifiés (aucun test console)."
