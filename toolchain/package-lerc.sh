#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
[ "$#" = 2 ] || { echo "Usage : $0 MODE BUILD_OUTPUT" >&2; exit 2; }
mode=$1 out=$(realpath -e "$2") prefix=$2/prefix
toolchain=$(cd "$(dirname "$0")" && pwd)
read -r version commit license notice <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["version"],j["commit"],j["license_sha256"],j["notice_sha256"])' "$toolchain/lerc.lock.json")"
src="$out/lerc-$commit"
printf '%s  %s\n' "$license" "$src/LICENSE" "$notice" "$src/NOTICE" | sha256sum -c -
case "$mode" in
 host) runtime='-lstdc++ -lm';;
 debug|release) runtime='-lc++ -lc++abi -lm';;
 *) exit 2;;
esac
test -s "$prefix/lib/libLerc.a"
mkdir -p "$prefix/share/licenses/lerc" "$prefix/lib/cmake/Lerc"
cp "$src/LICENSE" "$src/NOTICE" "$prefix/share/licenses/lerc/"
cp "$toolchain/lerc.lock.json" "$prefix/share/"
cp "$toolchain/LercConfig.cmake" "$prefix/lib/cmake/Lerc/"
printf '%s\n' "$mode" > "$prefix/share/lerc-profile"
sed -i -e 's|^prefix=.*$|prefix=${pcfiledir}/../..|' -e "s|^Libs.private:.*|Libs.private: $runtime|" -e 's|^Cflags:.*|Cflags: -I${includedir} -DLERC_STATIC|' -e '/^Cflags.private:/d' "$prefix/lib/pkgconfig/Lerc.pc"
cat > "$out/lerc-version.cmake" <<CMAKE
include(CMakePackageConfigHelpers)
write_basic_package_version_file("$prefix/lib/cmake/Lerc/LercConfigVersion.cmake" VERSION $version COMPATIBILITY ExactVersion)
CMAKE
cmake -P "$out/lerc-version.cmake"
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
(
 cd "$prefix"
 test -z "$(find . -type l -print -quit)"
 test -z "$(find . -type f -name '*.so*' -print -quit)"
 find . -type f ! -path './share/lerc-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/lerc-artifacts.sha256
)
