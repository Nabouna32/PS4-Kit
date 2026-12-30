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
read -r commit sha < <(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["commit"],j["sha256"])' "$toolchain/qoi.lock.json")
printf '%s  %s\n' "$sha" "$archive" | sha256sum -c -
mkdir "$out"
# Extraire uniquement le header de référence et la notice.
src="$out/qoi-$commit"
tar -xzf "$archive" -C "$out" --no-same-owner --no-same-permissions \
  "qoi-$commit/qoi.h" "qoi-$commit/LICENSE"
python3 -B - "$toolchain/qoi.lock.json" "$src" <<'PYFILES'
import hashlib,json,sys
from pathlib import Path
lock=json.load(open(sys.argv[1])); root=Path(sys.argv[2])
for name, record in lock["files"].items():
    p=root/name
    if p.resolve()!=p or not p.is_file():
        raise ValueError("Source absente ou redirigée")
    data=p.read_bytes()
    if (hashlib.sha256(data).hexdigest()!=record["sha256"]
            or hashlib.sha1(f"blob {len(data)}\0".encode()+data).hexdigest()!=record["blob"]):
        raise ValueError("Blob source différent : "+name)
PYFILES
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH
case "$mode" in
 host) unset PS4_KIT_MODE; args=(-DCMAKE_C_COMPILER=clang-"$major" -DCMAKE_BUILD_TYPE=Release);;
 debug|release) python3 -B "$toolchain/verify-orbis-sdk.py" --output "$sdk"; export PS4_KIT_MODE="$mode"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
prefix="$out/prefix"
cmake -S "$toolchain/qoi" -B "$out/build" -G Ninja "${args[@]}" \
  "-DQOI_SOURCE=$src" "-DCMAKE_INSTALL_PREFIX=$prefix"
cmake --build "$out/build" --parallel 2
cmake --install "$out/build"
test -s "$prefix/lib/libqoi.a"
member=$(llvm-ar-"$major" t "$prefix/lib/libqoi.a")
case "$mode:$member" in host:ps4kit_qoi.c.o|debug:ps4kit_qoi.c.obj|release:ps4kit_qoi.c.obj) ;; *) echo "Archive inattendue : $member" >&2; exit 1 ;; esac
mkdir -p "$prefix/share/licenses/qoi"
cp "$src/LICENSE" "$prefix/share/licenses/qoi/"
cp "$toolchain/qoi.lock.json" "$prefix/share/"
printf '%s\n' "$mode" > "$prefix/share/qoi-profile"
if [[ $mode != host ]]; then sha256sum "$sdk/sdk-manifest.json" | cut -d' ' -f1 > "$prefix/share/sdk-manifest.sha256"; fi
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
(cd "$prefix"; test -z "$(find . -type l -print -quit)"
 test -z "$(find . -type f -name '*.so*' -print -quit)"
 find . -type f ! -path './share/qoi-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/qoi-artifacts.sha256)
