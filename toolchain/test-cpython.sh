#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
{ [ "$#" = 11 ] || [ "$#" = 12 ]; } || { echo "Usage : $0 MODE SDK PREFIX CREATE_FSELF OPENSSL EXPAT SQLITE BZIP2 XZ ZSTD ZLIB_PREFIX [explicit-paths|fd-policy]" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$(realpath -e "$3") fself=$4 openssl=$5 expat=$6 sqlite=$7 bzip2=$8 xz=$9 zstd=${10} zlib_root=$(realpath -e "${11}"); zlib="$zlib_root/lib/libz.a"
path_profile=${12:-core}
case "$path_profile" in core|explicit-paths|fd-policy) ;; *) exit 2;; esac
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$prefix/share/cpython-profile"
grep -Fx static-gil-no-dynamic-extensions "$prefix/share/cpython-capability"
runtime=$(cd "$toolchain/../runtime" && pwd)
cmp "$runtime/ps4-kit/fd.h" "$prefix/share/ps4-kit-fd.h"
cmp "$toolchain/cpython-3.14.11-fd-check.patch" "$prefix/share/cpython-3.14.11-fd-check.patch"
grep -Fx "fd-contract $(sha256sum "$runtime/ps4-kit/fd.h" | cut -d' ' -f1)" "$prefix/share/cpython-dependencies.txt"
grep -Fx "cpython-fd-patch $(sha256sum "$toolchain/cpython-3.14.11-fd-check.patch" | cut -d' ' -f1)" "$prefix/share/cpython-dependencies.txt"
if [ "$path_profile" = explicit-paths ] || [ "$path_profile" = fd-policy ]; then
    cmp "$toolchain/cpython-3.14.11-explicit-path.patch" "$prefix/share/cpython-3.14.11-explicit-path.patch"
    grep -Fx "cpython-path-patch $(sha256sum "$toolchain/cpython-3.14.11-explicit-path.patch" | cut -d' ' -f1)" "$prefix/share/cpython-dependencies.txt"
    grep -Ex 'cpython-getpath-frozen [0-9a-f]{64}' "$prefix/share/cpython-dependencies.txt"
fi
if [ "$path_profile" = fd-policy ]; then
    cmp "$runtime/ps4-kit/cpython-fd-policy.h" "$prefix/include/python3.14/ps4-kit/cpython-fd-policy.h"
    cmp "$runtime/ps4-kit/socket.h" "$prefix/share/ps4-kit-socket.h"
    cmp "$toolchain/cpython-3.14.11-orbis-fd-policy.patch" "$prefix/share/cpython-3.14.11-orbis-fd-policy.patch"
    grep -Fx "cpython-policy-patch $(sha256sum "$toolchain/cpython-3.14.11-orbis-fd-policy.patch" | cut -d' ' -f1)" "$prefix/share/cpython-dependencies.txt"
    grep -Fx "cpython-policy-header $(sha256sum "$runtime/ps4-kit/cpython-fd-policy.h" | cut -d' ' -f1)" "$prefix/share/cpython-dependencies.txt"
    grep -Fx "socket-contract $(sha256sum "$runtime/ps4-kit/socket.h" | cut -d' ' -f1)" "$prefix/share/cpython-dependencies.txt"
fi
(
    cd "$prefix"
    test -z "$(find . -type l -print -quit)"
    test "$(find . -type f ! -path './share/cpython-artifacts.sha256' -printf '.' | wc -c)" = "$(wc -l < share/cpython-artifacts.sha256)"
    sha256sum --quiet -c share/cpython-artifacts.sha256
)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
unset PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
if grep -Fx 'uname-contract unavailable-orbis' "$prefix/share/cpython-dependencies.txt"; then
    [ "$mode" != host ]
    grep -Fx '/* #undef HAVE_UNAME */' "$prefix/include/python3.14/pyconfig.h"
    llvm-nm-${llvm_major} --undefined-only "$prefix/lib/libpython3.14.a" > "$tmp/python-undefined.txt"
    if grep -E ' U uname$' "$tmp/python-undefined.txt"; then exit 1; fi
fi
pcroot="$sdk/lib/pkgconfig"
cc="$sdk/bin/ps4-kit-cc"
cxx="$sdk/bin/ps4-kit-c++"
args=(-DCMAKE_TOOLCHAIN_FILE="$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}" "-DPS4KitPython_SDK=$sdk")
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    cc=clang-${llvm_major}
    cxx=clang++-${llvm_major}
    pcroot="$zlib_root/lib/pkgconfig"
    grep -Fx "zlib-host 1.4 $(sha256sum "$zlib" | cut -d' ' -f1)" "$prefix/share/cpython-dependencies.txt"
    args=(-DCMAKE_C_COMPILER=clang-${llvm_major} "-DPS4KitPython_HOST_ZLIB_ROOT=$zlib_root")
    openssl req -x509 -newkey rsa:2048 -nodes -days 1 -subj /CN=localhost \
        -addext subjectAltName=DNS:localhost -keyout "$tmp/tls.key" -out "$tmp/tls.crt" > "$tmp/tls-generate.log" 2>&1
else
    case "$mode" in debug|release) ;; *) exit 2;; esac
    export PS4_KIT_MODE="$mode"
    test "$(realpath "$zlib")" = "$sdk/lib/libz.a"
    grep -Fx "sdk $(sha256sum "$sdk/sdk-manifest.json" | cut -d' ' -f1)" "$prefix/share/cpython-dependencies.txt"
    cmp "$toolchain/cpython-3.14.11-orbis-semaphore.patch" "$prefix/share/cpython-3.14.11-orbis-semaphore.patch"
    grep -Fx "cpython-orbis-semaphore-patch $(sha256sum "$toolchain/cpython-3.14.11-orbis-semaphore.patch" | cut -d' ' -f1)" "$prefix/share/cpython-dependencies.txt"
    grep -Fx "zlib 1.4 $(sha256sum "$zlib" | cut -d' ' -f1)" "$prefix/share/cpython-dependencies.txt"
fi
bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib_root" > "$tmp/zlib.identity"
cmp "$tmp/zlib.identity" "$prefix/share/cpython-zlib.identity"
cmp "$tmp/zlib.identity" "$openssl/share/openssl-zlib.identity"
declare -A providers=( [openssl]="$openssl" [expat]="$expat" [sqlite]="$sqlite" [bzip2]="$bzip2" [xz]="$xz" [zstd]="$zstd" )
for name in openssl expat sqlite bzip2 xz zstd; do
    root=${providers[$name]}
    grep -Fx "$mode" "$root/share/$name-profile"
    (cd "$root"; sha256sum --quiet -c "share/$name-artifacts.sha256")
    grep -E "^$name [^ ]+ $(sha256sum "$root/share/$name-artifacts.sha256" | cut -d' ' -f1)$" "$prefix/share/cpython-dependencies.txt"
done
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$openssl/lib/pkgconfig:$expat/lib/pkgconfig:$sqlite/lib/pkgconfig:$bzip2/lib/pkgconfig:$xz/lib/pkgconfig:$zstd/lib/pkgconfig:$pcroot"
pkg-config --exact-version=3.14.11 ps4kit-python
test "$(realpath "$(pkg-config --path ps4kit-python)")" = "$prefix/lib/pkgconfig/ps4kit-python.pc"
read -r -a cflags <<< "$(pkg-config --static --cflags ps4kit-python)"
read -r -a libs <<< "$(pkg-config --static --libs ps4kit-python)"
# La zlib doit être exactement l'archive testée, même sur l'hôte où -lz
# pourrait autrement sélectionner une bibliothèque partagée.
for i in "${!libs[@]}"; do
    if [ "${libs[$i]}" = -lz ]; then libs[$i]=$zlib; fi
done
archives=("$prefix/lib/libpython3.14.a" "$openssl/lib/libssl.a" "$openssl/lib/libcrypto.a"
          "$expat/lib/libexpat.a" "$sqlite/lib/libsqlite3.a" "$bzip2/lib/libbz2.a"
          "$xz/lib/liblzma.a" "$zstd/lib/libzstd.a" "$zlib")
trace_check() {
    local trace=$1 archive selected
    for archive in "${archives[@]}"; do
        selected=$(grep -m1 -E "/${archive##*/}(\\(|$)" "$trace" | sed 's/(.*$//')
        test "$(realpath "$selected")" = "$(realpath "$archive")"
    done
}
check_binary() {
    local binary=$1
    if [ "$mode" = host ]; then
        timeout 40 "$binary" "$prefix/lib/python314.zip" "$tmp/tls.crt" "$tmp/tls.key"
    else
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$binary" -out="$binary.oelf" --eboot "$binary.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$binary.oelf" -P "$sdk/cmake/check-oelf.cmake"
        python3 -B "$toolchain/check-oelf-dynamic.py" "$binary.oelf"
        sha256sum "$binary.oelf"
    fi
}
policy_flags=()
policy_cmake=OFF
if [ "$path_profile" = fd-policy ]; then
    policy_flags=(-DPS4KIT_TEST_FD_POLICY)
    policy_cmake=ON
fi
for lang in c cpp; do
    driver=$cc; std=c11; xlang=c
    if [ "$lang" = cpp ]; then driver=$cxx; std=c++20; xlang=c++; fi
    "$driver" -std="$std" -x "$xlang" "${cflags[@]}" "${policy_flags[@]}" -c "$toolchain/test-cpython.c" -o "$tmp/$lang.o"
    "$driver" "$tmp/$lang.o" -Wl,-t "${libs[@]}" -o "$tmp/$lang" > "$tmp/$lang.trace" 2>&1 || { cat "$tmp/$lang.trace" >&2; exit 1; }
    trace_check "$tmp/$lang.trace"
    check_binary "$tmp/$lang"
done
mkdir "$tmp/consumer"
cp "$toolchain/test-cpython.c" "$tmp/consumer/probe.c"
cat > "$tmp/consumer/CMakeLists.txt" <<'EOF'
cmake_minimum_required(VERSION 3.20)
project(cpython_embed C)
find_package(PS4KitPython 3.14.11 EXACT CONFIG REQUIRED PATHS "${PYTHON_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe probe.c)
target_link_libraries(probe PRIVATE PS4KitPython::Python)
if(ENABLE_FD_POLICY)
  target_compile_definitions(probe PRIVATE PS4KIT_TEST_FD_POLICY)
endif()
target_link_options(probe PRIVATE -Wl,-t)
EOF
cmake -S "$tmp/consumer" -B "$tmp/build" -G Ninja "${args[@]}" \
    "-DPYTHON_PREFIX=$prefix" "-DENABLE_FD_POLICY=$policy_cmake" "-DPS4KitPython_OPENSSL=$openssl" "-DPS4KitPython_EXPAT=$expat" \
    "-DPS4KitPython_SQLITE=$sqlite" "-DPS4KitPython_BZIP2=$bzip2" "-DPS4KitPython_XZ=$xz" "-DPS4KitPython_ZSTD=$zstd"
cmake --build "$tmp/build" > "$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace" >&2; exit 1; }
trace_check "$tmp/cmake.trace"
check_binary "$tmp/build/probe"
if [ "$path_profile" = explicit-paths ] || [ "$path_profile" = fd-policy ]; then
    "$cc" -std=c17 -Wall -Wextra -Werror "${cflags[@]}" -c "$toolchain/test-cpython-path-runtime.c" -o "$tmp/path.o"
    "$cc" "$tmp/path.o" -Wl,-t "${libs[@]}" -o "$tmp/path-probe" >"$tmp/path.trace" 2>&1 || { cat "$tmp/path.trace" >&2; exit 1; }
    trace_check "$tmp/path.trace"
    if [ "$mode" = host ]; then
        mkdir -p "$tmp/fixture/app/bin" "$tmp/fixture/app/runtime"
        printf 'synthetic executable path\n' >"$tmp/fixture/app/bin/runner"
        chmod 700 "$tmp/fixture/app/bin/runner"
        printf 'home = %s\n' "$tmp/fixture/app/runtime" >"$tmp/fixture/app/pyvenv.cfg"
        zip="$prefix/lib/python314.zip"
        exe="$tmp/fixture/app/bin/runner"
        root="$tmp/fixture/app/runtime"
        timeout 40 "$tmp/path-probe" "$zip" "$root" "$exe" "$root" explicit
        timeout 40 "$tmp/path-probe" "$zip" "$root" "$exe" "$tmp/fixture/app" partial
        # Un ZIP demandé mais inexistant reste une erreur, sans retour au chemin par défaut.
        if timeout 40 "$tmp/path-probe" "$tmp/fixture/missing.zip" "$root" "$exe" "$root" explicit >"$tmp/missing.log" 2>&1; then
            cat "$tmp/missing.log" >&2; exit 1
        fi
        grep -F 'CPython path initialization failed' "$tmp/missing.log"
    else
        check_binary "$tmp/path-probe"
    fi
fi
echo "CPython $mode : consommation C/C++/CMake qualifiée (aucun test console)."
