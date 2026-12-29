#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 5 ] || { echo "Usage : $0 MODE SDK ARCHIVE FMT OUTPUT" >&2; exit 2; }
mode=$1 sdk=$2 archive=$(realpath -e "$3") fmt=$(realpath -e "$4") out=$5
toolchain=$(cd "$(dirname "$0")" && pwd)
for path in "$sdk" "$archive" "$fmt" "$out"; do [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || exit 2; done
test ! -e "$out"
read -r version commit sha license fmt_version <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["version"],j["commit"],j["sha256"],j["license_sha256"],j["fmt_version"])' "$toolchain/spdlog.lock.json")"
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
grep -Fx "$mode" "$fmt/share/fmt-profile"
(cd "$fmt"; sha256sum --quiet -c share/fmt-artifacts.sha256)
mkdir "$out"
sha256sum "$fmt/share/fmt-artifacts.sha256" | cut -d' ' -f1 >"$out/fmt-manifest"
tar -xzf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/spdlog-$commit"
printf '%s  %s\n' "$license" "$src/LICENSE" | sha256sum -c -
patch -p1 --fuzz=0 -d "$src" <"$toolchain/spdlog-1.17.0-orbis.patch"
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH
case "$mode" in
 host) unset PS4_KIT_MODE; args=(-DCMAKE_C_COMPILER=clang-${llvm_major} -DCMAKE_CXX_COMPILER=clang++-${llvm_major} -DCMAKE_BUILD_TYPE=Release);;
 debug|release) export PS4_KIT_MODE="$mode"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
cmake -S "$src" -B "$out/build" -G Ninja "${args[@]}" \
    -DBUILD_SHARED_LIBS=OFF -DSPDLOG_BUILD_SHARED=OFF -DSPDLOG_BUILD_PIC=ON -DSPDLOG_DEBUG_POSTFIX= \
    -DSPDLOG_BUILD_EXAMPLE=OFF -DSPDLOG_BUILD_EXAMPLE_HO=OFF -DSPDLOG_BUILD_TESTS=OFF -DSPDLOG_BUILD_TESTS_HO=OFF -DSPDLOG_BUILD_BENCH=OFF \
    -DSPDLOG_FMT_EXTERNAL=ON -DSPDLOG_FMT_EXTERNAL_HO=OFF -DSPDLOG_USE_STD_FORMAT=OFF "-DSPDLOG_PS4_KIT_FMT_ROOT=$fmt" \
    -DSPDLOG_DISABLE_DEFAULT_LOGGER=OFF -DSPDLOG_PREVENT_CHILD_FD=OFF -DSPDLOG_FWRITE_UNLOCKED=ON -DSPDLOG_NO_TZ_OFFSET=OFF \
    -DSPDLOG_NO_EXCEPTIONS=OFF -DSPDLOG_NO_THREAD_ID=OFF -DSPDLOG_NO_TLS=OFF -DSPDLOG_CLOCK_COARSE=OFF \
    -DSPDLOG_INSTALL=ON -DCMAKE_CXX_STANDARD=17 -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_INCLUDEDIR=include "-DCMAKE_INSTALL_PREFIX=$out/prefix"
cmake --build "$out/build" --parallel "${JOBS:-2}"
cmake --install "$out/build"
test -s "$out/prefix/lib/libspdlog.a"
test ! -d "$out/prefix/include/spdlog/fmt/bundled"
