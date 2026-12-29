#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 4 ] || { echo "Usage : $0 MODE BUILD_OUTPUT OPENSSL ZLIB" >&2; exit 2; }
mode=$1 out=$(realpath -e "$2") openssl=$(realpath -e "$3") zlib=$(realpath -e "$4")
toolchain=$(cd "$(dirname "$0")" && pwd)
prefix="$out/prefix" src="$out/libssh-0.12.2"
grep -Fx "$mode" "$openssl/share/openssl-profile"
(cd "$openssl"; sha256sum --quiet -c share/openssl-artifacts.sha256)
bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib" >"$out/verify-zlib.identity"
cmp "$out/verify-zlib.identity" "$out/zlib-identity"
cmp "$out/zlib-identity" "$openssl/share/openssl-zlib.identity"
for feature in HAVE_LIBCRYPTO WITH_SFTP; do grep -Fx "#define $feature 1" "$out/build/config.h"; done
for feature in WITH_SERVER WITH_EXEC WITH_INSECURE_NONE WITH_PCAP WITH_GSSAPI; do
    grep -Fx "/* #undef $feature */" "$out/build/config.h"
done
test -s "$prefix/lib/libssh.a"
test ! -e "$prefix/include/libssh/server.h"
undefined=$(llvm-nm-${llvm_major} -u "$prefix/lib/libssh.a")
defined=$(llvm-nm-${llvm_major} --defined-only --extern-only "$prefix/lib/libssh.a")
if grep -E '[[:space:]](fork|vfork|execve|execv|execvp|system|popen)$' <<< "$undefined" >/dev/null ||
   grep -E '[[:space:]](ssh_bind_listen|ssh_bind_accept|sftp_server_new)$' <<< "$defined" >/dev/null; then
    echo "Contrat client seul / sans processus invalide" >&2
    exit 1
fi
mkdir -p "$prefix/share/licenses/libssh" "$prefix/lib/pkgconfig"
cp "$src/COPYING" "$prefix/share/licenses/libssh/"
cp "$toolchain/libssh.lock.json" "$toolchain/libssh-0.12.2-explicit-client.patch" "$prefix/share/"
cp "$toolchain/libssh-0.12.2-fd-contract.patch" "$prefix/share/"
cp "$toolchain/../runtime/ps4-kit/fd.h" "$prefix/share/ps4-kit-fd.h"
python3 - "$src" "$out/build/build.ninja" "$prefix/share/licenses/libssh" <<'PY'
from pathlib import Path
import re,sys
src,ninja,out=map(Path,sys.argv[1:])
names=set(re.findall(r'external/([^ /]+\.c)',ninja.read_text()))
if names != {"bcrypt_pbkdf.c","blowfish.c","sntrup761.c"}:
    raise SystemExit(f"Notices externes à réviser : {names}")
for name in sorted(names):
    text=(src/"src/external"/name).read_text()
    notice=re.match(r'(?:/\*.*?\*/\s*)+',text,re.S)
    if notice is None:
        raise SystemExit(f"Notice manquante : {name}")
    (out/(name+".notice")).write_text(notice.group())
PY
printf '%s\n' "$mode" >"$prefix/share/libssh-profile"
sha256sum "$openssl/share/openssl-artifacts.sha256" | cut -d' ' -f1 >"$prefix/share/libssh-openssl.sha256"
cp "$out/zlib-identity" "$prefix/share/libssh-zlib.identity"
cat >"$prefix/lib/pkgconfig/libssh.pc" <<'PC'
prefix=@{pcfiledir}/../..
libdir=@{prefix}/lib
includedir=@{prefix}/include
Name: libssh
Description: SSH client library (explicit configuration)
Version: 0.12.2
Libs: -L@{libdir} -lssh
Cflags: -I@{includedir}
Requires.private: libcrypto = 3.5.10, zlib = 1.4
PC
sed -i 's/@{/$\{/g' "$prefix/lib/pkgconfig/libssh.pc"
if [ "$mode" = host ]; then echo 'Libs.private: -pthread -lm -ldl -lrt' >>"$prefix/lib/pkgconfig/libssh.pc"
else echo 'Libs.private: -pthread -lm -lSceNet' >>"$prefix/lib/pkgconfig/libssh.pc"; fi
cp "$toolchain/libssh-config.cmake" "$prefix/lib/cmake/libssh/libssh-config.cmake"
# Les exports de build amont sont remplacés par la cible relocalisée explicite.
for config in "$prefix/lib/cmake/libssh"/libssh-config-debug.cmake "$prefix/lib/cmake/libssh"/libssh-config-release.cmake; do
    if test -f "$config"; then rm -- "$config"; fi
done
(cd "$prefix"; test -z "$(find . -type l -print -quit)"
 test -z "$(find . -name '*.so*' -print -quit)"
 find . -type f ! -path './share/libssh-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/libssh-artifacts.sha256)
