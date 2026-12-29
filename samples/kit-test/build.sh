#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
mode=${1:?Debug ou Release}
[[ $mode == Debug || $mode == Release ]] || exit 2
version=${KIT_TEST_VERSION:-00.00}
build="${2:?répertoire de compilation par mode}"
exec python3 -B scripts/disk_guard.py --kit-build --dest "$build" --peak-bytes 500000000 -- \
    bash -euo pipefail -c '
mode=$1
version=$2
build=$(realpath -m -- "$3")
mkdir -p -- "$build"
python3 -B scripts/managed-log.py --root "$build" run configure -- cmake -S samples/kit-test -B "$build" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="${SDK:?export PS4 Kit qualifié}/cmake/ps4-kit.cmake" \
    -DCMAKE_BUILD_TYPE="$mode" -DKIT_TEST_VERSION="$version"
python3 -B scripts/managed-log.py --root "$build" run build -- cmake --build "$build"
stage=$(mktemp -d "$build/stage.XXXXXXXX")
mkdir "$stage/sce_sys"
cp "$build/kit_test_eboot/eboot.bin" "$stage/"
cp samples/kit-test/sce_sys/icon0.png "$stage/sce_sys/"
GP4_FILES_MODE=1 NO_RIGHT_SPRX=1 python3 -B scripts/managed-log.py --root "$build" run kit-test -- bash scripts/make-pkg.sh "$stage" PKIT00001 \
    "PS4 Kit Test" "$version" PS4KITTEST "$stage-out"
' kit-test "$mode" "$version" "$build"
