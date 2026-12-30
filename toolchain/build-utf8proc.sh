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
read -r commit sha < <(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["commit"],j["sha256"])' "$toolchain/utf8proc.lock.json")
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
mkdir "$out"
# CMake amont, données Unicode et notice : extraire les seuls fichiers verrouillés.
src="$out/utf8proc-$commit"
tar -xzf "$archive" -C "$out" --no-same-owner --no-same-permissions \
  "utf8proc-$commit/utf8proc.c" "utf8proc-$commit/utf8proc.h" \
  "utf8proc-$commit/utf8proc_data.c" "utf8proc-$commit/LICENSE.md" \
  "utf8proc-$commit/CMakeLists.txt" "utf8proc-$commit/utils.cmake" \
  "utf8proc-$commit/cmake/utf8proc-config.cmake.in" "utf8proc-$commit/libutf8proc.pc.cmakein"
python3 -B - "$toolchain/utf8proc.lock.json" "$src" <<'PYFILES'
import hashlib,json,sys
from pathlib import Path
lock=json.load(open(sys.argv[1])); root=Path(sys.argv[2])
for name, record in lock["files"].items():
    p=root/name
    assert p.resolve()==p and p.is_file()
    data=p.read_bytes()
    assert hashlib.sha256(data).hexdigest()==record["sha256"]
    assert hashlib.sha1(f"blob {len(data)}\0".encode()+data).hexdigest()==record["blob"]
PYFILES
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH
case "$mode" in
 host) unset PS4_KIT_MODE; args=(-DCMAKE_C_COMPILER=clang-"$major" -DCMAKE_BUILD_TYPE=Release);;
 debug|release) python3 -B "$toolchain/verify-orbis-sdk.py" --output "$sdk"; export PS4_KIT_MODE="$mode"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
prefix="$out/prefix"
cmake -S "$src" -B "$out/build" -G Ninja "${args[@]}" \
  -DBUILD_SHARED_LIBS=OFF -DUTF8PROC_ENABLE_TESTING=OFF -DUTF8PROC_INSTALL=ON \
  -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_INCLUDEDIR=include "-DCMAKE_INSTALL_PREFIX=$prefix"
cmake --build "$out/build" --parallel 2
cmake --install "$out/build"
# Le PC amont contient des chemins absolus et UTF8PROC_EXPORTS ; la cible
# statique exige une racine relocalisable et UTF8PROC_STATIC comme CMake amont.
install -m 0644 "$toolchain/libutf8proc.pc" "$prefix/lib/pkgconfig/libutf8proc.pc"
test -s "$prefix/lib/libutf8proc.a"
member=$(llvm-ar-"$major" t "$prefix/lib/libutf8proc.a")
case "$mode:$member" in host:utf8proc.c.o|debug:utf8proc.c.obj|release:utf8proc.c.obj) ;; *) echo "Archive inattendue : $member" >&2; exit 1 ;; esac
mkdir -p "$prefix/share/licenses/utf8proc"
cp "$src/LICENSE.md" "$prefix/share/licenses/utf8proc/"
cp "$toolchain/utf8proc.lock.json" "$prefix/share/"
printf '%s\n' "$mode" > "$prefix/share/utf8proc-profile"
if [[ $mode != host ]]; then sha256sum "$sdk/sdk-manifest.json" | cut -d' ' -f1 > "$prefix/share/sdk-manifest.sha256"; fi
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
(cd "$prefix"; test -z "$(find . -type l -print -quit)"
 test -z "$(find . -type f -name '*.so*' -print -quit)"
 find . -type f ! -path './share/utf8proc-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/utf8proc-artifacts.sha256)
