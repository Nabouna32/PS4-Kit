#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
toolchain=$(cd "$(dirname "$0")" && pwd -P)
source "$toolchain/orbis-runtime.lock"
major="${LLVM_VERSION%%.*}"
[[ $# == 4 ]] || { echo "Usage : $0 MODE SDK ARCHIVE OUT" >&2; exit 2; }
mode=$1 sdk=$2 archive=$(realpath -e "$3") out=$4
for path in "$sdk" "$archive" "$out"; do [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || exit 2; done
[[ ! -e $out && ! -L $out ]] || { echo "Sortie existante" >&2; exit 2; }
read -r release version sha license patchsha < <(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(*(j[k] for k in ("release","version","sha256","license_sha256","patch_sha256")))' "$toolchain/libevent.lock.json")
patch_file="$toolchain/libevent-2.1.13-orbis-descriptors-entropy.patch"
printf '%s  %s\n' "$sha" "$archive" "$patchsha" "$patch_file" | sha256sum -c -
mkdir "$out"
tar -xzf "$archive" -C "$out" --no-same-owner --no-same-permissions
src="$out/libevent-$release"
printf '%s  %s\n' "$license" "$src/LICENSE" | sha256sum -c -
patch -p1 --fuzz=0 -d "$src" < "$patch_file"
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH
case "$mode" in
 host) unset PS4_KIT_MODE; args=(-DCMAKE_C_COMPILER=clang-"$major" -DCMAKE_CXX_COMPILER=clang++-"$major" -DCMAKE_BUILD_TYPE=Release);;
 debug|release) python3 -B "$toolchain/verify-orbis-sdk.py" --output "$sdk"; export PS4_KIT_MODE="$mode"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}"
   -DEVENT__PS4_KIT=ON -DEVENT__HAVE_KQUEUE:BOOL=OFF -DEVENT__HAVE_EPOLL_CREATE:BOOL=OFF -DEVENT__HAVE_EPOLL_CREATE1:BOOL=OFF -DEVENT__HAVE_EPOLL_CTL:BOOL=OFF -DEVENT__HAVE_DEVPOLL:BOOL=OFF
   -DEVENT__HAVE_EVENTFD:BOOL=OFF -DEVENT__HAVE_PIPE2:BOOL=OFF -DEVENT__HAVE_ACCEPT4:BOOL=OFF);;
 *) exit 2;;
esac
prefix="$out/prefix"
cmake -S "$src" -B "$out/build" -G Ninja "${args[@]}" \
  -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DEVENT__LIBRARY_TYPE=STATIC -DEVENT__DISABLE_OPENSSL=ON -DEVENT__DISABLE_THREAD_SUPPORT=OFF \
  -DEVENT__DISABLE_TESTS=ON -DEVENT__DISABLE_REGRESS=ON -DEVENT__DISABLE_SAMPLES=ON -DEVENT__DISABLE_BENCHMARK=ON \
  -DCMAKE_DISABLE_FIND_PACKAGE_Git=ON -DCMAKE_EXPORT_NO_PACKAGE_REGISTRY=ON -DCMAKE_FIND_USE_PACKAGE_REGISTRY=FALSE -DCMAKE_FIND_USE_SYSTEM_PACKAGE_REGISTRY=FALSE -DEVENT__DOXYGEN=OFF -DCMAKE_POSITION_INDEPENDENT_CODE=ON "-DCMAKE_INSTALL_PREFIX=$prefix"
cmake --build "$out/build" --parallel "${JOBS:-4}"
bash "$toolchain/package-libevent.sh" "$mode" "$sdk" "$out"
