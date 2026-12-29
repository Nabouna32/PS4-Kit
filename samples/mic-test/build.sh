#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
mode=${1:?Debug ou Release}
[[ $mode == Debug || $mode == Release ]] || exit 2
version=${MIC_TEST_VERSION:-00.00}
build="${2:?répertoire de compilation par mode}"
cmake -S samples/mic-test -B "$build" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="${SDK:?export PS4 Kit qualifié}/cmake/ps4-kit.cmake" \
    -DCMAKE_BUILD_TYPE="$mode" -DMIC_TEST_VERSION="$version"
cmake --build "$build"
stage=$(mktemp -d "$build/stage.XXXXXXXX")
mkdir "$stage/sce_sys"
cp "$build/mic_test_eboot/eboot.bin" "$stage/"
cp samples/mic-test/sce_sys/icon0.png "$stage/sce_sys/"
GP4_FILES_MODE=1 NO_RIGHT_SPRX=1 bash scripts/make-pkg.sh "$stage" MICT00001 \
    "Mic Test" "$version" MICTEST000 "$stage-out"
