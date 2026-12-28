#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
[ "$#" = 3 ] || { echo "Usage : $0 MODE BUILD_OUTPUT FMT" >&2; exit 2; }
mode=$1 out=$(realpath -e "$2") fmt=$(realpath -e "$3") prefix=$2/prefix
toolchain=$(cd "$(dirname "$0")" && pwd)
grep -Fx "$mode" "$fmt/share/fmt-profile"
(cd "$fmt"; sha256sum --quiet -c share/fmt-artifacts.sha256)
sha256sum "$fmt/share/fmt-artifacts.sha256" | cut -d' ' -f1 | cmp - "$out/fmt-manifest"
test -s "$prefix/lib/libspdlog.a"
test ! -d "$prefix/include/spdlog/fmt/bundled"
grep -Fx 'SPDLOG_FMT_EXTERNAL:BOOL=ON' "$out/build/CMakeCache.txt"
grep -Fx 'SPDLOG_DEBUG_POSTFIX:STRING=' "$out/build/CMakeCache.txt"
grep -Fx 'SPDLOG_PREVENT_CHILD_FD:BOOL=OFF' "$out/build/CMakeCache.txt"
mkdir -p "$prefix/share/licenses/spdlog"
cp "$out/spdlog-79524ddd08a4ec981b7fea76afd08ee05f83755d/LICENSE" "$prefix/share/licenses/spdlog/"
cp "$toolchain/spdlog.lock.json" "$toolchain/spdlog-1.17.0-orbis.patch" "$prefix/share/"
cp "$out/fmt-manifest" "$prefix/share/spdlog-fmt-manifest.sha256"
printf '%s\n' "$mode" >"$prefix/share/spdlog-profile"
printf '%s\n' 'Static C++17/PIC; external compiled fmt 12.2.1 exact; local logging, default logger enabled; PREVENT_CHILD_FD OFF; TCP/UDP target rejected, no network qualification.' >"$prefix/share/spdlog-build-contract"
pc="$prefix/lib/pkgconfig/spdlog.pc"
sed -i 's|^prefix=.*$|prefix=${pcfiledir}/../..|;s/^Requires:.*/Requires: fmt = 12.2.1/' "$pc"
cp "$toolchain/spdlog-profile.cmake" "$prefix/lib/cmake/spdlog/"
cp "$out/build/spdlogConfig.cmake" "$prefix/lib/cmake/spdlog/spdlogConfig.cmake"
sed -i '1i include("${CMAKE_CURRENT_LIST_DIR}/spdlog-profile.cmake")' "$prefix/lib/cmake/spdlog/spdlogConfig.cmake"
sed -i 's|find_dependency(fmt CONFIG)|find_dependency(fmt 12.2.1 EXACT CONFIG PATHS "${SPDLOG_FMT_ROOT}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)|' "$prefix/lib/cmake/spdlog/spdlogConfig.cmake"
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
(cd "$prefix"; test -z "$(find . -type l -print -quit)"
 test -z "$(find . -name '*.so*' -print -quit)"
 find . -type f ! -path './share/spdlog-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/spdlog-artifacts.sha256)
