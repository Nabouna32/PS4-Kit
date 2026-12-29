#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
{ [ "$#" = 8 ] || [ "$#" = 9 ]; } || { echo "Usage : $0 MODE BUILD_OUTPUT ZLIB BZIP2 XZ ZSTD EXPAT OPENSSL [LZ4]" >&2; exit 2; }
mode=$1 out=$(realpath -e "$2") prefix=$2/prefix; shift 2
zlib=$1 bz=$2 xz=$3 zstd=$4 expat=$5 ssl=$6
toolchain=$(cd "$(dirname "$0")" && pwd)
source "$toolchain/libarchive-closure.sh"
archive_closure "$mode" "$@"
mkdir -p "$prefix/share/licenses/libarchive" "$prefix/lib/cmake/LibArchive"
cp "$out/libarchive-3.8.12/COPYING" "$prefix/share/licenses/libarchive/"
# Le récapitulatif amont renvoie aux notices individuelles pour compress et BLAKE2.
python3 -B - "$out/libarchive-3.8.12/libarchive" "$prefix/share/licenses/libarchive" <<'PYNOTICE'
import pathlib, re, sys
source, dest = map(pathlib.Path, sys.argv[1:])
for name in ("archive_read_support_filter_compress.c", "archive_write_add_filter_compress.c",
             "archive_blake2.h", "archive_blake2_impl.h", "archive_blake2s_ref.c", "archive_blake2sp_ref.c"):
    text = (source / name).read_text()
    match = re.match(r"(?:\s*/\*.*?\*/)+", text, re.S)
    if not match or "Copyright" not in match.group(0):
        raise SystemExit("Notice manquante: " + name)
    (dest / (name + ".notice")).write_text(match.group(0) + "\n")
PYNOTICE
cp "$toolchain/libarchive.lock.json" "$toolchain/libarchive-3.8.12-no-external-filter.patch" "$toolchain/libarchive-3.8.12-orbis-static.patch" "$toolchain/libarchive-3.8.12-declared-flags.patch" "$toolchain/libarchive-3.8.12-no-process-object.patch" "$toolchain/libarchive-3.8.12-expat-header.patch" "$prefix/share/"
cp "$toolchain/LibArchiveConfig.cmake" "$toolchain/LibArchiveConfigVersion.cmake" "$prefix/lib/cmake/LibArchive/"
cp "$out/build/config.h" "$prefix/share/libarchive-config.h"
printf '%s\n' "$mode" > "$prefix/share/libarchive-profile"
archive_manifest > "$prefix/share/libarchive-dependencies.sha256"
printf '%s\n' "$archive_feature" > "$prefix/share/libarchive-feature-profile"
bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib" > "$prefix/share/libarchive-zlib.identity"
cat > "$prefix/lib/pkgconfig/libarchive.pc" <<'PC'
prefix=${pcfiledir}/../..
libdir=${prefix}/lib
includedir=${prefix}/include

Name: libarchive
Description: Libarchive statique sans filtres externes (PS4 Kit)
Version: 3.8.12
Cflags: -I${includedir}
Libs: -L${libdir} -larchive
Libs.private: -ldl
Requires.private: bzip2 = 1.0.8, liblzma = 5.8.5, libzstd = 1.6.0, expat = 2.11.0, libcrypto = 3.5.10, zlib = 1.4
PC
if [ "$archive_feature" = lz4 ]; then
    grep -Fx "#define HAVE_LIBLZ4 1" "$out/build/config.h"
    sed -i 's/^Requires.private:.*/&, liblz4 = 1.12.0/' "$prefix/lib/pkgconfig/libarchive.pc"
else
    if grep -E '^#define HAVE_LIBLZ4 ' "$out/build/config.h"; then exit 1; fi
fi
# Interdit la fermeture qui contient des symboles de lancement de processus.
llvm-nm-${llvm_major} --undefined-only "$prefix/lib/libarchive.a" > "$out/undefined-symbols.txt"
if grep -E ' U (fork|vfork|waitpid|posix_spawnp|execve|execv|execvp|system|popen)$' "$out/undefined-symbols.txt"; then exit 1; fi
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
(
 cd "$prefix"
 test ! -d bin
 find . -type f ! -path './share/libarchive-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/libarchive-artifacts.sha256
)
