#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 4 ] || [ "$#" = 5 ] || { echo "Usage : $0 MODE SDK PREFIX CREATE_FSELF [GENISOIMAGE]" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$3 fself=$4 generator=${5:-}
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$prefix/share/libudfread-profile"
(cd "$prefix"; sha256sum --quiet -c share/libudfread-artifacts.sha256)
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
pkg-config --exact-version=1.2.0 libudfread
test "$(realpath "$(pkg-config --path libudfread)")" = "$(realpath "$prefix/lib/pkgconfig/libudfread.pc")"
read -r -a cflags <<< "$(pkg-config --static --cflags libudfread)"
read -r -a libs <<< "$(pkg-config --static --libs libudfread)"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"
args=(-DCMAKE_TOOLCHAIN_FILE="$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}")
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    cc=clang-${llvm_major}; cxx=clang++-${llvm_major}
    args=(-DCMAKE_C_COMPILER=clang-${llvm_major})
    test -x "$generator"
    "$generator" --version | grep -F 'genisoimage 1.1.11'
    mkdir -p "$tmp/root/nested"
    python3 - "$tmp/root" <<'PY'
from pathlib import Path
import sys
root=Path(sys.argv[1])
(root/'nested'/'payload.bin').write_bytes(bytes((i*37+11)%256 for i in range(7003)))
(root/'hello.txt').write_text('PS4-Kit UDF synthétique\n', encoding='utf-8')
(root/'empty.txt').write_bytes(b'')
(root/'nested'/'café.txt').write_text('café UDF\n',encoding='utf-8')
PY
    "$generator" -quiet -udf -J -R -input-charset utf-8 -V PS4KIT_UDF_TEST -o "$tmp/synthetic.udf" "$tmp/root"
    sha256sum "$tmp/synthetic.udf" > "$tmp/image.sha256"
    cat "$tmp/image.sha256"
else
    case "$mode" in debug|release) ;; *) exit 2;; esac
    export PS4_KIT_MODE="$mode"
fi
check_trace() {
    local trace=$1 selected
    selected=$(grep -m1 -E '/libudfread.a(\(|$)' "$trace" | sed 's/(.*$//')
    test "$(realpath "$selected")" = "$(realpath "$prefix/lib/libudfread.a")"
}
check_binary() {
    local binary=$1
    if [ "$mode" = host ]; then
        timeout 10 "$binary" "$tmp/synthetic.udf"
        sha256sum -c "$tmp/image.sha256"
    else
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$binary" -out="$binary.oelf" --eboot "$binary.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$binary.oelf" -P "$sdk/cmake/check-oelf.cmake"
        sha256sum "$binary.oelf"
    fi
}
for lang in c cpp; do
    driver=$cc; std=c11; xlang=c
    if [ "$lang" = cpp ]; then driver=$cxx; std=c++20; xlang=c++; fi
    "$driver" -std="$std" -Wall -Wextra -Werror -x "$xlang" "${cflags[@]}" -c "$toolchain/test-libudfread.c" -o "$tmp/$lang.o"
    "$driver" "$tmp/$lang.o" -Wl,-t "${libs[@]}" -o "$tmp/$lang" > "$tmp/$lang.trace" 2>&1 || { cat "$tmp/$lang.trace" >&2; exit 1; }
    check_trace "$tmp/$lang.trace"
    check_binary "$tmp/$lang"
done
mkdir "$tmp/consumer"
cp "$toolchain/test-libudfread.c" "$tmp/consumer/probe.c"
cat > "$tmp/consumer/CMakeLists.txt" <<'EOF'
cmake_minimum_required(VERSION 3.20)
project(udfread_consumer C)
find_package(libudfread 1.2.0 EXACT CONFIG REQUIRED PATHS "${UDFREAD_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe probe.c)
target_link_libraries(probe PRIVATE libudfread::udfread)
target_link_options(probe PRIVATE -Wl,-t)
EOF
cmake -S "$tmp/consumer" -B "$tmp/build" -G Ninja "${args[@]}" "-DUDFREAD_PREFIX=$prefix"
cmake --build "$tmp/build" > "$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace" >&2; exit 1; }
check_trace "$tmp/cmake.trace"
check_binary "$tmp/build/probe"
echo "libudfread $mode : consommation ordinaire ; aucun test console"
