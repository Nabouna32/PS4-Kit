#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 5 ] || { echo "Usage : $0 MODE SDK PREFIX ZLIB_PREFIX CREATE_FSELF" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$(realpath -e "$3") zlib=$(realpath -e "$4") fself=$5
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$prefix/share/libjpeg-turbo-profile"
(cd "$prefix"; sha256sum --quiet -c share/libjpeg-turbo-artifacts.sha256)
"$toolchain/check-zlib-provider.sh" "$mode" "$zlib" | cmp - "$prefix/share/libjpeg-turbo-zlib.identity"
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$zlib/lib/pkgconfig"
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
for name in libjpeg libturbojpeg; do
    pkg-config --exact-version=3.2.2 "$name"
    test "$(realpath "$(pkg-config --path "$name")")" = "$prefix/lib/pkgconfig/$name.pc"
done
test "$(realpath "$(pkg-config --path zlib)")" = "$zlib/lib/pkgconfig/zlib.pc"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
case "$mode" in
 host) unset PS4_KIT_MODE; cc=clang-${llvm_major}; cxx=clang++-${llvm_major}; args=(-DCMAKE_C_COMPILER=clang-${llvm_major});;
 debug|release) export PS4_KIT_MODE="$mode"; cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
check() {
    local trace=$1 exe=$2 profile=${3:-both} name selected
    local names=(jpeg turbojpeg)
    case "$profile" in
      jpeg) names=(jpeg);;
      turbo) names=(turbojpeg);;
    esac
    for name in "${names[@]}"; do
        selected=$(grep -m1 -E "/lib$name[.]a(\\(|$)" "$trace" | sed 's/(.*$//')
        test "$(realpath "$selected")" = "$prefix/lib/lib$name.a"
    done
    if [ "$profile" = jpeg ]; then
        if grep -Eq '/lib(z|turbojpeg)[.]a(\(|$)' "$trace"; then
            echo "Dépendance JPEG inattendue" >&2; return 1
        fi
    else
    selected=$(grep -m1 -E '/libz[.]a(\(|$)' "$trace" | sed 's/(.*$//')
    test "$(realpath "$selected")" = "$zlib/lib/libz.a"
    fi
    if [ "$profile" = turbo ] && grep -Eq '/libjpeg[.]a(\(|$)' "$trace"; then
        echo "Archive JPEG externe inutile au profil TurboJPEG" >&2; return 1
    fi
    if [ "$mode" = host ]; then
        local path="$tmp/$(basename "$exe")"
        unset JSIMD_FORCESSE2 JSIMD_FORCESSE JSIMD_FORCEMMX JSIMD_FORCE3DNOW JSIMD_FORCENONE
        "$exe" "$path-default.png"
        JSIMD_FORCENONE=1 "$exe" "$path-scalar.png"
        JSIMD_FORCESSE2=1 "$exe" "$path-sse2.png"
        if [ "$profile" != jpeg ]; then
        cmp "$path-default.png" "$path-scalar.png"
        cmp "$path-default.png" "$path-sse2.png"
        printf '%s  %s\n' c88c71db597432bb86efb1f02b64f25fd3a920b545c8b3b1b0b353c5eabb530d "$path-default.png" | sha256sum -c -
        fi
    else
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$exe" -out="$exe.oelf" --eboot "$exe.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$exe.oelf" -P "$sdk/cmake/check-oelf.cmake"
        python3 -B "$toolchain/check-oelf-dynamic.py" "$exe.oelf"
    fi
}
read -r -a cflags <<< "$(pkg-config --static --cflags libjpeg libturbojpeg)"
read -r -a libs <<< "$(pkg-config --static --libs libjpeg libturbojpeg)"
"$cc" -std=c17 -Wall -Wextra -Werror "${cflags[@]}" "$toolchain/test-libjpeg-turbo.c" -Wl,-t "${libs[@]}" -o "$tmp/c" >"$tmp/c.trace" 2>&1 || { cat "$tmp/c.trace"; exit 1; }
check "$tmp/c.trace" "$tmp/c"
"$cxx" -std=c++17 -Wall -Wextra -Werror "${cflags[@]}" -x c++ "$toolchain/test-libjpeg-turbo.c" -Wl,-t "${libs[@]}" -o "$tmp/cxx" >"$tmp/cxx.trace" 2>&1 || { cat "$tmp/cxx.trace"; exit 1; }
check "$tmp/cxx.trace" "$tmp/cxx"
for profile in jpeg turbo; do
    case "$profile" in
      jpeg) package=libjpeg; define=PS4KIT_JPEG_ONLY;;
      turbo) package=libturbojpeg; define=PS4KIT_TURBO_ONLY;;
    esac
    read -r -a cflags <<< "$(pkg-config --static --cflags "$package")"
    read -r -a libs <<< "$(pkg-config --static --libs "$package")"
    "$cc" -std=c17 -Wall -Wextra -Werror "-D$define" "${cflags[@]}" "$toolchain/test-libjpeg-turbo.c" -Wl,-t "${libs[@]}" -o "$tmp/$profile" >"$tmp/$profile.trace" 2>&1 || { cat "$tmp/$profile.trace"; exit 1; }
    check "$tmp/$profile.trace" "$tmp/$profile" "$profile"
done
mkdir "$tmp/consumer"
cp "$toolchain/test-libjpeg-turbo.c" "$tmp/consumer/"
cat >"$tmp/consumer/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(jpeg_consumer C)
find_package(libjpeg-turbo 3.2.2 EXACT CONFIG REQUIRED PATHS "${JPEG_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe test-libjpeg-turbo.c)
target_compile_features(probe PRIVATE c_std_17)
target_link_libraries(probe PRIVATE libjpeg-turbo::jpeg-static libjpeg-turbo::turbojpeg-static)
target_link_options(probe PRIVATE -Wl,-t)
CMAKE
cmake -G Ninja -S "$tmp/consumer" -B "$tmp/build" "${args[@]}" "-DJPEG_PREFIX=$prefix" "-DLIBJPEG_TURBO_ZLIB_LIBRARY=$zlib/lib/libz.a" "-DLIBJPEG_TURBO_ZLIB_HEADER_DIR=$zlib/include"
cmake --build "$tmp/build" >"$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace"; exit 1; }
check "$tmp/cmake.trace" "$tmp/build/probe"
echo "libjpeg-turbo $mode C/C++/CMake : PASS"
