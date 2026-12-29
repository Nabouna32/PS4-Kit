#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Build the isolated LLVM / wchar16 candidate. This is not a full SDK.
set -Eeuo pipefail
HERE="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)"
source "$HERE/orbis-runtime.lock"
[[ "$#" == 1 ]] || { echo "Usage: $0 PREPARED_WORKSPACE" >&2; exit 2; }
export PSB="$(realpath -e -- "$1")"
python3 -B "$HERE/prepare-runtime.py" verify --output "$PSB"
export OPENORBIS="$PSB/base"
export PS4_SYSROOT="$PSB/sysroot"
export PS4_KIT="$(dirname -- "$HERE")"
export CLANG_VER="${LLVM_VERSION%%.*}"
# Keep generated Python bytecode outside the immutable source inputs.
export PYTHONDONTWRITEBYTECODE=1
export JOBS="${JOBS:-8}"
[[ "$JOBS" =~ ^[1-9][0-9]*$ ]] || { echo "Invalid JOBS" >&2; exit 2; }
unset CFLAGS CXXFLAGS CPPFLAGS LDFLAGS CMAKE_TOOLCHAIN_FILE CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH
source "$HERE/env.sh"
need "$PS4_CC" "$PS4_CXX" "$PS4_AR" "$PS4_RANLIB" cmake ninja
[[ "$("$PS4_CC" --version | head -n1)" == *"version $LLVM_VERSION "* ]] || {
    echo "Expected Clang $LLVM_VERSION" >&2; exit 1;
}
SRC="$PSB/src/llvm-project-$LLVM_VERSION.src"
[[ -f "$OPENORBIS/include/pthread.h" ]] || {
    echo "OpenOrbis headers missing" >&2; exit 1;
}
bash "$HERE/prepare-sysroot.sh"
FLAGS="$PS4_BASE_FLAGS -fshort-wchar -ffile-prefix-map=$PSB=/ps4-kit-orbis-runtime"
# The pinned Orbis C runtime provides clock_gettime via libkernel and the
# kit clock wrapper, not a separate librt. A STATIC_LIBRARY try_compile
# cannot prove library availability. Set the actual target contract here;
# qualify std::chrono in a real executable link before export.
cmake -G Ninja -S "$SRC/runtimes" -B "$PSB/build/libcxx" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="$PS4_SYSROOT" \
    -DCMAKE_INSTALL_LIBDIR=lib \
    -DCMAKE_SYSTEM_NAME=FreeBSD \
    -DCMAKE_C_COMPILER="$PS4_CC" -DCMAKE_CXX_COMPILER="$PS4_CXX" \
    -DCMAKE_AR="$(command -v "$PS4_AR")" -DCMAKE_RANLIB="$(command -v "$PS4_RANLIB")" \
    -DCMAKE_C_COMPILER_TARGET="$PS4_TARGET" -DCMAKE_CXX_COMPILER_TARGET="$PS4_TARGET" \
    -DCMAKE_C_FLAGS="$FLAGS" -DCMAKE_CXX_FLAGS="$FLAGS" -DCMAKE_ASM_FLAGS="$FLAGS" \
    -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY \
    -DLIBCXX_HAS_RT_LIB=OFF \
    -DLLVM_ENABLE_RUNTIMES="libcxx;libcxxabi;libunwind" \
    -DLLVM_INCLUDE_TESTS=OFF \
    -DLIBCXX_ENABLE_SHARED=OFF -DLIBCXX_ENABLE_STATIC=ON \
    -DLIBCXX_ENABLE_STATIC_ABI_LIBRARY=ON -DLIBCXX_STATICALLY_LINK_ABI_IN_STATIC_LIBRARY=OFF \
    -DLIBCXX_CXX_ABI=libcxxabi -DLIBCXX_HAS_MUSL_LIBC=ON -DLIBCXX_HAS_PTHREAD_API=ON \
    -DLIBCXX_ENABLE_FILESYSTEM=ON -DLIBCXX_ENABLE_TIME_ZONE_DATABASE=OFF \
    -DLIBCXX_USE_COMPILER_RT=OFF -DLIBCXX_INCLUDE_TESTS=OFF -DLIBCXX_INCLUDE_BENCHMARKS=OFF \
    -DLIBCXXABI_ENABLE_SHARED=OFF -DLIBCXXABI_ENABLE_STATIC=ON \
    -DLIBCXXABI_HAS_PTHREAD_API=ON -DLIBCXXABI_HAS_CXA_THREAD_ATEXIT_IMPL=ON \
    -DLIBCXXABI_USE_LLVM_UNWINDER=ON -DLIBCXXABI_ENABLE_STATIC_UNWINDER=OFF \
    -DLIBCXXABI_INCLUDE_TESTS=OFF \
    -DLIBUNWIND_ENABLE_SHARED=OFF -DLIBUNWIND_ENABLE_STATIC=ON \
    -DLIBUNWIND_IS_BAREMETAL=ON -DLIBUNWIND_INCLUDE_TESTS=OFF

ninja -C "$PSB/build/libcxx" -j "$JOBS" cxx cxxabi unwind
ninja -C "$PSB/build/libcxx" -j "$JOBS" install-cxx install-cxxabi install-unwind
python3 -B "$HERE/prepare-runtime.py" verify --output "$PSB"
for library in libc++.a libc++abi.a libunwind.a; do
    [[ -s "$PS4_SYSROOT/lib/$library" ]] || { echo "Missing runtime archive: $library" >&2; exit 1; }
    sha256sum "$PS4_SYSROOT/lib/$library"
done
