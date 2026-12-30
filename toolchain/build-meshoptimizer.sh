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
read -r version commit sha < <(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(*(j[k] for k in ("version","commit","sha256")))' "$toolchain/meshoptimizer.lock.json")
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
mkdir "$out"
src="$out/meshoptimizer-$commit"
# Ne matérialiser que les sources de la bibliothèque, CMake et sa notice.
python3 -B - "$toolchain/meshoptimizer.lock.json" "$archive" "$src" <<'PYFILES'
import hashlib,json,sys,tarfile
from pathlib import Path
lock=json.load(open(sys.argv[1])); root=Path(sys.argv[3])
with tarfile.open(sys.argv[2]) as source:
    for name,record in lock["files"].items():
        path=Path(name)
        if path.is_absolute() or ".." in path.parts or not (name in ("CMakeLists.txt","LICENSE.md") or path.parent==Path("src")):
            raise ValueError("Chemin source inattendu")
        member=source.getmember(root.name+"/"+name)
        if not member.isfile() or not 0<member.size<=1024*1024:
            raise ValueError("Source non régulière ou hors budget")
        data=source.extractfile(member).read()
        if hashlib.sha256(data).hexdigest()!=record["sha256"] or hashlib.sha1(f"blob {len(data)}\0".encode()+data).hexdigest()!=record["blob"]:
            raise ValueError("Blob source inattendu")
        target=root/path; target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(data)
PYFILES
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH
case "$mode" in
 host) unset PS4_KIT_MODE; args=(-DCMAKE_CXX_COMPILER=clang++-"$major" -DCMAKE_BUILD_TYPE=Release "-DCMAKE_CXX_FLAGS=-march=btver2 -ffile-prefix-map=$out=/ps4-kit/meshoptimizer-$version"); runtime='-lstdc++ -lm';;
 debug|release) python3 -B "$toolchain/verify-orbis-sdk.py" --output "$sdk"; export PS4_KIT_MODE="$mode"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}" "-DCMAKE_CXX_FLAGS=-ffile-prefix-map=$out=/ps4-kit/meshoptimizer-$version"); runtime='-lc++ -lm';;
 *) exit 2;;
esac
prefix="$out/prefix"
cmake -S "$src" -B "$out/build" -G Ninja "${args[@]}" \
  -DMESHOPT_BUILD_DEMO=OFF -DMESHOPT_BUILD_GLTFPACK=OFF -DMESHOPT_BUILD_SHARED_LIBS=OFF \
  -DMESHOPT_INSTALL=ON -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DCMAKE_INSTALL_LIBDIR=lib \
  -DCMAKE_INSTALL_INCLUDEDIR=include "-DCMAKE_INSTALL_PREFIX=$prefix"
cmake --build "$out/build" --target meshoptimizer --parallel "${JOBS:-4}"
cmake --install "$out/build"
test -s "$prefix/lib/libmeshoptimizer.a"
if grep -aqF "$out" "$prefix/lib/libmeshoptimizer.a"; then echo "Chemin de build dans archive" >&2; exit 1; fi
mkdir -p "$prefix/share/licenses/meshoptimizer" "$prefix/lib/pkgconfig"
cp "$src/LICENSE.md" "$prefix/share/licenses/meshoptimizer/"
cp "$toolchain/meshoptimizer.lock.json" "$prefix/share/"
printf '%s\n' "$mode" > "$prefix/share/meshoptimizer-profile"
if [[ $mode != host ]]; then sha256sum "$sdk/sdk-manifest.json" | cut -d' ' -f1 > "$prefix/share/sdk-manifest.sha256"; fi
cat > "$prefix/lib/pkgconfig/meshoptimizer.pc" <<EOFPC
prefix=\${pcfiledir}/../..
libdir=\${prefix}/lib
includedir=\${prefix}/include
Name: meshoptimizer
Description: Mesh optimization and compression library
Version: $version
Libs: -L\${libdir} -lmeshoptimizer
Libs.private: $runtime
Cflags: -I\${includedir}
EOFPC
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
(cd "$prefix"; test -z "$(find . -type l -print -quit)"
 test -z "$(find . -type f -name '*.so*' -print -quit)"
 test "$(find lib -name '*.a' -printf '%f\n')" = libmeshoptimizer.a
 find . -type f ! -path './share/meshoptimizer-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/meshoptimizer-artifacts.sha256)
