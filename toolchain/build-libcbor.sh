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
read -r commit sha < <(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["commit"],j["sha256"])' "$toolchain/libcbor.lock.json")
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
mkdir "$out"
# Extraire uniquement les fichiers du verrou, après contrôle de chaque blob.
src="$out/libcbor-$commit"
python3 -B - "$toolchain/libcbor.lock.json" "$archive" "$src" "$commit" <<'PYFILES'
import hashlib,json,sys,tarfile
from pathlib import Path, PurePosixPath
lock=json.load(open(sys.argv[1])); root=Path(sys.argv[3])
with tarfile.open(sys.argv[2], "r:gz") as archive:
    for name, record in lock["files"].items():
        rel=PurePosixPath(name)
        if rel.is_absolute() or ".." in rel.parts or rel.as_posix()!=name:
            raise ValueError("Nom de fichier source invalide")
        member=archive.getmember("libcbor-"+sys.argv[4]+"/"+name)
        if not member.isfile() or member.size>4*1024*1024:
            raise ValueError("Fichier source invalide")
        data=archive.extractfile(member).read()
        if (hashlib.sha256(data).hexdigest()!=record["sha256"]
                or hashlib.sha1(f"blob {len(data)}\0".encode()+data).hexdigest()!=record["blob"]):
            raise ValueError("Blob source différent : "+name)
        p=root/name
        p.parent.mkdir(parents=True,exist_ok=True)
        with p.open("xb") as f: f.write(data)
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
  -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTING=OFF -DWITH_TESTS=OFF -DWITH_EXAMPLES=OFF -DWITH_BENCHMARKS=OFF \
  -DSANITIZE=OFF -DCOVERAGE=OFF -DCMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE=OFF \
  -DCBOR_BUFFER_GROWTH=2 -DCBOR_MAX_STACK_SIZE=2048 -DCBOR_MAX_UNCHECKED_DECLARED_SIZE=16 \
  -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_INCLUDEDIR=include "-DCMAKE_INSTALL_PREFIX=$prefix"
cmake --build "$out/build" --parallel 2
cmake --install "$out/build"
# Le PC amont contient un prefix absolu.
sed -i 's|^prefix=.*$|prefix=${pcfiledir}/../..|' "$prefix/lib/pkgconfig/libcbor.pc"
test -s "$prefix/lib/libcbor.a"
mkdir -p "$prefix/share/licenses/libcbor"
cp "$src/LICENSE.md" "$src/LICENSES/MIT.txt" "$prefix/share/licenses/libcbor/"
cp "$toolchain/libcbor.lock.json" "$prefix/share/"
printf '%s\n' "$mode" > "$prefix/share/libcbor-profile"
if [[ $mode != host ]]; then sha256sum "$sdk/sdk-manifest.json" | cut -d' ' -f1 > "$prefix/share/sdk-manifest.sha256"; fi
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
(cd "$prefix"; test -z "$(find . -type l -print -quit)"
 test -z "$(find . -type f -name '*.so*' -print -quit)"
 find . -type f ! -path './share/libcbor-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/libcbor-artifacts.sha256)
