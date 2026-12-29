#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 4 ] || { echo "Usage : $0 MODE SDK ARCHIVE OUT" >&2; exit 2; }
mode=$1 sdk=$2 archive=$(realpath -e "$3") out=$4
toolchain=$(cd "$(dirname "$0")" && pwd)
for path in "$sdk" "$archive" "$out"; do [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || exit 2; done
test ! -e "$out"
read -r version sha shalong <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["archive_version"],j["sha256"],j["sha512"])' "$toolchain/tinyxml.lock.json")"
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
printf '%s  %s\n' "$shalong" "$archive" | sha512sum -c -
mkdir "$out"
src="$out/tinyxml-$version"
# Extraire uniquement les six fichiers produit et la notice (pas de métadonnée
# AppleDouble, exemple, documentation générée ou fixture de test).
mapfile -t files < <(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(*("tinyxml-"+j["archive_version"]+"/"+p for p in j["files_sha256"]),sep="\n")' "$toolchain/tinyxml.lock.json")
tar -xzf "$archive" -C "$out" --no-same-owner --no-same-permissions "${files[@]}"
python3 -B - "$toolchain/tinyxml.lock.json" "$src" <<'PY'
import hashlib,json,sys
from pathlib import Path
for name,expected in json.loads(Path(sys.argv[1]).read_text())["files_sha256"].items():
    if hashlib.sha256((Path(sys.argv[2])/name).read_bytes()).hexdigest()!=expected:
        raise SystemExit("Source TinyXML legacy différente : "+name)
PY
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH
case "$mode" in
 host) unset PS4_KIT_MODE; args=(-DCMAKE_CXX_COMPILER=clang++-${llvm_major} -DCMAKE_BUILD_TYPE=Release);;
 debug|release) export PS4_KIT_MODE="$mode"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
mkdir "$out/driver"
cp "$toolchain/tinyxml-build.cmake" "$out/driver/CMakeLists.txt"
cmake -S "$out/driver" -B "$out/build" -G Ninja "${args[@]}" \
    "-DTINYXML_SOURCE=$src" -DCMAKE_CXX_STANDARD=17 -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_INCLUDEDIR=include "-DCMAKE_INSTALL_PREFIX=$out/prefix"
cmake --build "$out/build" --parallel "${JOBS:-2}"
cmake --install "$out/build"
test -s "$out/prefix/lib/libtinyxml.a"
