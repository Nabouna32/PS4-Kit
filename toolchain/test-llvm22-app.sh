#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
root=$(cd "$(dirname "$0")/.." && pwd -P)
sdk=$(realpath -e -- "${1:?Usage: test-llvm22-app.sh SDK}")
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
unset CFLAGS CXXFLAGS CPPFLAGS LDFLAGS CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH CC CXX CMAKE_PREFIX_PATH
cmake -G Ninja -S "$root/samples/hello-llvm22" -B "$work" \
    -DCMAKE_TOOLCHAIN_FILE="$sdk/cmake/ps4-kit.cmake" -DCMAKE_BUILD_TYPE=Release -DTEST_GRAPHICS=ON
cmake --build "$work"
llvm-readelf-${llvm_major} -h -l -d "$work/hello" >"$work/report"
grep -q 'ELF64' "$work/report"
grep -q 'X86-64' "$work/report"
grep -q 'PIE' "$work/report"
grep -q 'libkernel.so' "$work/report"
grep -q ' TLS ' "$work/report"
echo 'PASS Orbis C/C++ LLVM 22, ELF linked, not executed'
