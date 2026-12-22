#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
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
for std in 17 20; do
  for platform in host orbis; do
    dir="$tmp/$platform-$std"
    flags=(-DCMAKE_CXX_COMPILER=clang++-22)
    if [[ $platform == orbis ]]; then flags=(-DCMAKE_TOOLCHAIN_FILE="$sdk/cmake/ps4-kit.cmake"); fi
    cmake -G Ninja -S samples/glm -B "$dir" -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_STANDARD="$std" \
      -DCMAKE_CXX_STANDARD_REQUIRED=ON -DGLM_PORT="$port" "${flags[@]}"
    cmake --build "$dir"
    if [[ $platform == host ]]; then
      "$dir/kit-glm"
    else
      OO_PS4_TOOLCHAIN="$sdk" "$convert" -in="$dir/kit-glm" -out="$dir/app.oelf" \
        --eboot "$dir/eboot.bin" --paid 0x3800000000000055
      test -s "$dir/eboot.bin"
      cmake -DOELF="$dir/app.oelf" -P "$sdk/cmake/check-oelf.cmake"
    fi
  done
done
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
echo "GLM 1.0.3, hôte, liaison Orbis, cache et trois refus vérifiés"
