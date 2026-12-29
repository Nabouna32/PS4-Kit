#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
cd "$(dirname "$0")/.."
sdk=$(realpath -e "${1:?SDK}")
archive=$(realpath -e "${2:?Archive GLM}")
convert=$(realpath -e "${3:?create-fself}")
export PS4_KIT_MODE=debug
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
./ps4-kit verify --output "$sdk"
port="$tmp/glm"
install_glm() { ./ps4-kit port glm --archive "$archive" --output "$port"; }
install_glm
test -s "$port/licenses/glm/copying.txt"
before=$(stat -c '%i %y' "$port/include/glm/glm.hpp")
install_glm
test "$before" = "$(stat -c '%i %y' "$port/include/glm/glm.hpp")"
# Un paquet commun, manifeste exhaustif et PC sans bibliothèque.
manifest="$port/share/glm-artifacts.sha256"
test "$(wc -l < "$manifest")" = 436
(cd "$port"; sha256sum --quiet -c share/glm-artifacts.sha256)
test "$(find "$port" -type f | wc -l)" = 437
test -z "$(find "$port" -type l -print -quit)"
cp -a "$port" "$tmp/relocated"
for prefix in "$port" "$tmp/relocated"; do
  export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
  unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
  pkg-config --exact-version=1.0.3 glm
  test "$(realpath "$(pkg-config --path glm)")" = "$prefix/lib/pkgconfig/glm.pc"
  test -z "$(pkg-config --static --libs glm)"
  read -r -a cflags <<< "$(pkg-config --cflags glm)"
  for std in 17 20; do
    for platform in host debug release; do
      dir="$tmp/$(basename "$prefix")-$platform-$std"
      if [[ $platform == host ]]; then
        unset PS4_KIT_MODE
        flags=(-DCMAKE_CXX_COMPILER=clang++-${llvm_major})
        buildtype=Debug
      else
        export PS4_KIT_MODE=$platform
        flags=(-DCMAKE_TOOLCHAIN_FILE="$sdk/cmake/ps4-kit.cmake")
        buildtype=${platform^}
      fi
      cmake -G Ninja -S samples/glm -B "$dir" -DCMAKE_BUILD_TYPE="$buildtype" -DCMAKE_CXX_STANDARD="$std" \
        -DCMAKE_CXX_STANDARD_REQUIRED=ON -DGLM_PORT="$prefix" "${flags[@]}"
      cmake --build "$dir"
      if [[ $platform == host ]]; then
        "$dir/kit-glm"
        clang++-${llvm_major} -std=c++"$std" "${cflags[@]}" samples/glm/main.cpp -o "$dir/pkg-probe"
        "$dir/pkg-probe"
      else
        OO_PS4_TOOLCHAIN="$sdk" "$convert" -in="$dir/kit-glm" -out="$dir/app.oelf" \
          --eboot "$dir/eboot.bin" --paid 0x3800000000000055
        test -s "$dir/eboot.bin"
        cmake -DOELF="$dir/app.oelf" -P "$sdk/cmake/check-oelf.cmake"
      fi
    done
  done
done
mkdir "$tmp/wrong"
cat > "$tmp/wrong/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.22)
project(wrong NONE)
find_package(glm 1.0.2 EXACT CONFIG REQUIRED PATHS "${GLM_PORT}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
CMAKE
if cmake -S "$tmp/wrong" -B "$tmp/wrong-build" -DGLM_PORT="$port" >"$tmp/error" 2>&1; then exit 1; fi
grep -q '1.0.2' "$tmp/error"
if ./ps4-kit port glm --archive "$port/glmConfig.cmake" --output "$tmp/bad" 2>"$tmp/error"; then exit 1; fi
grep -q 'Empreinte incorrecte' "$tmp/error"
test ! -e "$tmp/bad"
printf 'collision' >"$port/include/glm/glm.hpp"
if install_glm 2>"$tmp/error"; then exit 1; fi
grep -q 'altérée' "$tmp/error"
test "$(cat "$port/include/glm/glm.hpp")" = collision
mkdir "$tmp/kit"
touch "$tmp/kit/sdk-manifest.json"
if ./ps4-kit port glm --archive "$archive" --output "$tmp/kit/glm" 2>"$tmp/error"; then exit 1; fi
grep -q 'distinct du SDK' "$tmp/error"
echo "GLM 1.0.3, hôte, Debug/Release, relocation, PC/CMake exact et refus vérifiés"
